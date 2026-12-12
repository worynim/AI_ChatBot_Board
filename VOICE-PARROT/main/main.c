#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <esp_heap_caps.h>
#include <esp_log.h>
#include <esp_random.h>
#include <esp_sleep.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include <driver/gpio.h>
#include <driver/usb_serial_jtag.h>

#include "audio_io.h"
#include "board_config.h"
#include "buttons.h"
#include "display.h"
#include "effects.h"
#include "parrot_config.h"
#include "rec_buffer.h"
#include "waveform.h"

static const char *TAG = "parrot";

#define UI_REFRESH_MS  50   // 녹음/재생 중 화면 갱신 주기
#define STOP_WAIT_MS   200  // 재생을 멈추라고 한 뒤 기다리는 최대 시간

static QueueHandle_t button_queue;  // 항목: button_event_t
static TaskHandle_t play_handle;
static TaskHandle_t mic_handle;
static rec_buffer_t rec;

static volatile parrot_state_t state = PARROT_READY;
static volatile bool rec_full;     // 녹음 중 버퍼가 가득 참 (mic_task → main)
static volatile bool stop_play;    // 재생 중단 요청 (main → play_task)
static volatile bool playing;      // play_task가 재생 중
static volatile size_t play_pos;   // 재생 중인 원본 샘플 번호 (화면 커서용)
static volatile size_t play_out;   // 지금까지 재생한 샘플 수 (화면 시간용)
static size_t play_start, play_end;
static int32_t play_gain_q12;     // 재생 증폭 (Q12, 4096 = 1배)
static effect_t current_effect = EFFECT_NORMAL;
static effect_t play_effect;       // 지금 재생 중인 효과
static effect_state_t effect_st;   // play_task 전용 (ECHO 지연선 8KB라 스택에 두지 않는다)
static volatile bool mic_pause;    // 절전 전에 마이크 읽기를 멈추라는 요청 (main → mic_task)
static volatile bool mic_paused;   // mic_task가 멈춰서 깨워 주기를 기다리는 중

// 마이크를 항상 읽어 I2S에 오래된 소리가 쌓이지 않게 하고, 녹음 중에만 버퍼에 넣는다
static void mic_task(void *arg)
{
    int16_t pcm[PARROT_FRAME_SAMPLES];
    for (;;) {
        if (mic_pause) {
            mic_paused = true;
            ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
            mic_paused = false;
            continue;
        }
        int n = audio_io_read(pcm, PARROT_FRAME_SAMPLES);
        if (state != PARROT_RECORDING || rec_full) {
            continue;
        }
        for (int i = 0; i < n; i++) {
            if (!rec_buffer_append(&rec, pcm[i])) {
                rec_full = true;
                break;
            }
        }
    }
}

// 앞뒤 PARROT_FADE_SAMPLES 동안 소리를 서서히 키우고 줄여 뚝 소리를 막는다
static int16_t faded(int16_t s, size_t i, size_t start, size_t end)
{
    size_t from_start = i - start, to_end = end - 1 - i;
    size_t edge = from_start < to_end ? from_start : to_end;
    if (edge >= PARROT_FADE_SAMPLES) {
        return s;
    }
    return (int16_t)((int32_t)s * (int32_t)edge / PARROT_FADE_SAMPLES);
}

// 효과에 넘기는 원본: 증폭과 앞뒤 페이드를 입힌 녹음 샘플
static int16_t play_source(void *ctx, size_t i)
{
    (void)ctx;
    int32_t s = ((int32_t)rec_buffer_get(&rec, i) * play_gain_q12) >> 12;
    if (s > INT16_MAX) s = INT16_MAX;
    if (s < INT16_MIN) s = INT16_MIN;
    return faded((int16_t)s, i, play_start, play_end);
}

static void play_task(void *arg)
{
    int16_t pcm[PARROT_FRAME_SAMPLES];
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        playing = true;
        int64_t t0 = esp_timer_get_time();
        effect_start(&effect_st, play_effect, play_start, play_end);
        int64_t start_us = esp_timer_get_time() - t0, max_us = 0;
        // audio_io_write가 블로킹되며 20ms 주기로 재생 속도를 맞춘다
        for (;;) {
            t0 = esp_timer_get_time();
            size_t n = stop_play ? 0 : effect_render(&effect_st, play_source, NULL, pcm, PARROT_FRAME_SAMPLES);
            int64_t us = esp_timer_get_time() - t0;
            if (n == 0) break;
            if (us > max_us) max_us = us;
            audio_io_write(pcm, n);
            play_pos = effect_source_pos(&effect_st);
            play_out += n;
        }
        // 20ms 프레임 안에 충분히 끝나는지 확인용
        ESP_LOGI(TAG, "%s: start %d us, render max %d us / 20ms frame", effect_name(play_effect), (int)start_us,
                 (int)max_us);
        playing = false;
        if (!stop_play) {
            state = PARROT_READY;
        }
    }
}

static void stop_playback(void)
{
    if (!playing) {
        return;
    }
    stop_play = true;
    for (int waited = 0; playing && waited < STOP_WAIT_MS; waited += 5) {
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}

static void start_recording(void)
{
    stop_playback();
    rec_full = false;
    rec_buffer_clear(&rec);
    state = PARROT_RECORDING;
    ESP_LOGI(TAG, "rec start");
}

static bool has_recording(void)
{
    return rec.length >= PARROT_MIN_SAMPLES;
}

static void start_playback(void)
{
    stop_playback();
    if (!has_recording()) {
        state = PARROT_READY;
        return;
    }
    // 앞뒤 딸깍 소리 구간을 잘라낸다 (가득 차서 멈춘 경우 끝에는 버튼 소리가 없다)
    play_start = PARROT_TRIM_SAMPLES;
    play_end = rec_full ? rec.length : rec.length - PARROT_TRIM_SAMPLES;
    // 최대 진폭이 PARROT_NORMALIZE_PEAK가 되도록 키운다 (줄이지는 않는다)
    int32_t peak = rec_buffer_peak(&rec, play_start, play_end);
    int32_t gain = peak > 0 ? PARROT_NORMALIZE_PEAK * 4096 / peak : 4096;
    if (gain < 4096) gain = 4096;
    if (gain > PARROT_NORMALIZE_MAX_Q12) gain = PARROT_NORMALIZE_MAX_Q12;
    play_gain_q12 = gain;
    play_effect = current_effect;
    ESP_LOGI(TAG, "play %s: peak %d, gain %d.%02dx", effect_name(play_effect), (int)peak, (int)(gain / 4096),
             (int)(gain % 4096 * 100 / 4096));
    play_pos = play_effect == EFFECT_REVERSE ? play_end : play_start;
    play_out = 0;
    stop_play = false;
    state = PARROT_PLAYING;
    xTaskNotifyGive(play_handle);
}

static void stop_recording(void)
{
    state = PARROT_READY;  // mic_task가 더 넣지 않게 먼저 상태를 바꾼다
    ESP_LOGI(TAG, "rec stop: %u samples%s", (unsigned)rec.length, rec_full ? " (full)" : "");
    start_playback();
}

static void refresh_display(void)
{
    static uint8_t heights[WAVE_COLS];
    size_t samples_per_col = (rec_buffer_capacity(&rec) + WAVE_COLS - 1) / WAVE_COLS;
    parrot_view_t v = {
        .state = state,
        .effect = current_effect,
        .heights = heights,
        .cursor_col = -1,
    };
    v.filled_cols = waveform_columns(&rec, samples_per_col, heights, WAVE_COLS, WAVE_HALF_HEIGHT);

    if (state == PARROT_PLAYING) {
        v.cursor_col = (int)(play_pos / samples_per_col);
        v.effect = play_effect;
        v.tenths = (uint16_t)(play_out * 10 / PARROT_SAMPLE_RATE);
    } else {
        v.tenths = (uint16_t)(rec.length * 10 / PARROT_SAMPLE_RATE);
    }
    display_show(&v);
}

// 앵무새 짹짹: 2kHz→3.2kHz 80ms, 쉼 40ms, 3.2kHz→2.4kHz 80ms. 부팅할 때 한 번 만들어 들려준다
static void play_chirp(void)
{
    static const struct { int f0, f1, ms; } PARTS[] = {{2000, 3200, 80}, {0, 0, 40}, {3200, 2400, 80}};
    int16_t pcm[PARROT_FRAME_SAMPLES];
    size_t k = 0;
    for (size_t p = 0; p < sizeof(PARTS) / sizeof(PARTS[0]); p++) {
        int len = PARTS[p].ms * PARROT_SAMPLE_RATE / 1000, fade = PARROT_SAMPLE_RATE / 200;  // 앞뒤 5ms 페이드
        float phase = 0;
        for (int i = 0; i < len; i++) {
            float v = 0;
            if (PARTS[p].f0) {
                float f = PARTS[p].f0 + (float)(PARTS[p].f1 - PARTS[p].f0) * i / len;
                phase += 2.0f * (float)M_PI * f / PARROT_SAMPLE_RATE;
                int edge = i < len - 1 - i ? i : len - 1 - i;
                v = 8000.0f * sinf(phase) * (edge < fade ? (float)edge / fade : 1.0f);  // 약 -12dBFS
            }
            pcm[k++] = (int16_t)v;
            if (k == PARROT_FRAME_SAMPLES) {
                audio_io_write(pcm, k);
                k = 0;
            }
        }
    }
    if (k) {
        audio_io_write(pcm, k);
    }
}

static int64_t now_ms(void)
{
    return esp_timer_get_time() / 1000;
}

static bool any_button_down(void)
{
    return gpio_get_level(BUTTON1_GPIO) == 0 || gpio_get_level(BUTTON2_GPIO) == 0;
}

// 버튼을 뗄 때까지 기다린 뒤 그 누름 이벤트를 버린다
static void discard_wake_press(void)
{
    while (any_button_down()) {
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    vTaskDelay(pdMS_TO_TICKS(100));  // 버튼 태스크의 디바운스가 끝난 뒤
    xQueueReset(button_queue);
}

// 화면과 오디오를 끄고 버튼(LOW)으로 깨어나는 라이트 슬립. 녹음은 RAM에 그대로 남는다.
// 깨운 버튼 누름은 녹음/효과로 쓰지 않고 버린다.
// USB가 연결돼 있으면 화면만 끈다: 아낄 배터리가 없고, C3는 라이트 슬립 중 USB가 끊겨 업로드가 안 된다
static void idle_sleep(void)
{
    if (usb_serial_jtag_is_connected()) {
        ESP_LOGI(TAG, "screen off (USB connected: no light sleep)");
        display_set_power(false);
        while (!any_button_down()) {
            vTaskDelay(pdMS_TO_TICKS(20));
        }
        discard_wake_press();
        display_set_power(true);
        ESP_LOGI(TAG, "screen on");
        return;
    }

    mic_pause = true;
    while (!mic_paused) {
        vTaskDelay(pdMS_TO_TICKS(5));  // mic_task가 읽던 프레임을 마치고 멈출 때까지 (최대 20ms)
    }
    audio_io_suspend();
    display_set_power(false);

    // 잠자는 동안에도 버튼 풀업이 유지되도록 슬립용 핀 설정(절연)을 쓰지 않는다
    gpio_sleep_sel_dis(BUTTON1_GPIO);
    gpio_sleep_sel_dis(BUTTON2_GPIO);
    gpio_wakeup_enable(BUTTON1_GPIO, GPIO_INTR_LOW_LEVEL);
    gpio_wakeup_enable(BUTTON2_GPIO, GPIO_INTR_LOW_LEVEL);
    esp_sleep_enable_gpio_wakeup();

    do {
        ESP_LOGI(TAG, "sleep");
        vTaskDelay(pdMS_TO_TICKS(20));  // 로그가 다 나가도록
        esp_light_sleep_start();
        ESP_LOGI(TAG, "wake");
    } while (!any_button_down());  // 버튼이 눌려 있지 않으면 잘못 깬 것이라 다시 잔다

    discard_wake_press();

    audio_io_resume();
    display_set_power(true);
    mic_pause = false;
    xTaskNotifyGive(mic_handle);
}

// 쉬는 동안의 얼굴 애니메이션: 3~5초마다 0.15초 깜빡이고, 가끔 1초 동안 옆을 본다
static bool update_face(parrot_face_t *f, int64_t t)
{
    static int64_t next_blink, blink_end, next_look, look_end;
    parrot_face_t old = *f;
    if (t >= next_blink) {
        blink_end = t + 150;
        next_blink = t + 3000 + esp_random() % 2000;
    }
    if (t >= next_look) {
        f->look = (esp_random() & 1) ? 1 : -1;
        look_end = t + 1000;
        next_look = t + 4000 + esp_random() % 4000;
    }
    if (t >= look_end) {
        f->look = 0;
    }
    f->eyes_closed = t < blink_end;
    f->effect = current_effect;
    return f->eyes_closed != old.eyes_closed || f->look != old.look || f->effect != old.effect;
}

void app_main(void)
{
    button_queue = xQueueCreate(8, sizeof(button_event_t));

    display_init();  // 실패해도 계속 진행
    ESP_ERROR_CHECK(audio_io_init());

    ESP_LOGI(TAG, "free heap %u, largest block %u", (unsigned)esp_get_free_heap_size(),
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    if (!rec_buffer_init(&rec, PARROT_MAX_SECONDS, PARROT_CHUNK_SAMPLES)) {
        ESP_LOGE(TAG, "no memory for recording");
        abort();
    }
    ESP_LOGI(TAG, "recording up to %u.%u s, free heap left %u",
             (unsigned)(rec_buffer_capacity(&rec) / PARROT_SAMPLE_RATE),
             (unsigned)(rec_buffer_capacity(&rec) * 10 / PARROT_SAMPLE_RATE % 10),
             (unsigned)esp_get_free_heap_size());

    effect_init();  // 첫 ROBOT 재생이 늦어지지 않게 미리 계산
    play_chirp();
    ESP_ERROR_CHECK(buttons_init(button_queue));
    xTaskCreate(mic_task, "mic", 4096, NULL, 6, &mic_handle);
    xTaskCreate(play_task, "play", 4096, NULL, 6, &play_handle);

    parrot_state_t shown = PARROT_READY;
    bool face_shown = false;
    parrot_face_t face = {0};
    int64_t idle_since = now_ms();  // READY에서 마지막으로 무슨 일이 있었던 시각
    refresh_display();

    for (;;) {
        button_event_t ev;
        if (xQueueReceive(button_queue, &ev, pdMS_TO_TICKS(UI_REFRESH_MS)) == pdTRUE) {
            idle_since = now_ms();
            switch (ev) {
            case BTN_REC_DOWN:
                start_recording();
                break;
            case BTN_REC_UP:
                if (state == PARROT_RECORDING) {
                    stop_recording();
                }
                break;
            case BTN_EFFECT_NEXT:
            case BTN_EFFECT_PREV:
                if (state != PARROT_RECORDING) {
                    int step = ev == BTN_EFFECT_NEXT ? 1 : EFFECT_COUNT - 1;
                    current_effect = (current_effect + step) % EFFECT_COUNT;
                    ESP_LOGI(TAG, "effect: %s", effect_name(current_effect));
                    start_playback();  // 녹음이 없으면 효과만 바꾼다
                    refresh_display();
                }
                break;
            }
        }
        if (state == PARROT_RECORDING && rec_full) {
            stop_recording();  // 최대 길이에 닿으면 손을 떼지 않아도 바로 들려준다
        }

        parrot_state_t now = state;
        int64_t t = now_ms();
        if (now != PARROT_READY || playing) {
            idle_since = t;
        }
        if (t - idle_since >= PARROT_IDLE_SLEEP_S * 1000) {
            idle_sleep();
            idle_since = now_ms() - PARROT_FACE_DELAY_MS;  // 깨어나면 바로 얼굴
            face_shown = false;
            continue;
        }
        if (t - idle_since >= PARROT_FACE_DELAY_MS) {
            if (update_face(&face, t) || !face_shown) {
                display_show_face(&face);
                face_shown = true;
            }
        } else if (face_shown || now != shown || now != PARROT_READY) {
            face_shown = false;
            shown = now;
            refresh_display();
        }
    }
}
