#include <string.h>

#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include <nvs.h>

#include "adpcm.h"
#include "audio_io.h"
#include "buttons.h"
#include "display.h"
#include "packet.h"
#include "radio.h"
#include "walkie_config.h"

static const char *TAG = "walkie";

#define RX_QUEUE_DEPTH    8
#define PREBUFFER_FRAMES  3    // 60ms 지터 버퍼
#define RX_GAP_MS         100  // 이 시간 동안 패킷이 없으면 수신 종료로 본다
#define RX_DISPLAY_MS     200  // 마지막 수신 후 RX 표시 유지 시간
#define TX_COPIES         2    // 무선 손실 대비: 같은 패킷을 연속으로 보내는 횟수

static QueueHandle_t rx_queue;      // 항목: 검증된 패킷 원본 (PACKET_BYTES)
static QueueHandle_t button_queue;  // 항목: button_event_t
static nvs_handle_t nvs;

static volatile bool transmitting;
static volatile uint8_t current_group;
static volatile TickType_t last_rx_tick;

// Wi-Fi 태스크 컨텍스트: 검증과 큐 복사만 한다
static void on_radio_rx(const uint8_t *data, int len)
{
    static bool have_seq;
    static uint16_t last_seq;  // 직전에 큐에 넣은 seq. 같은 패킷의 사본을 거른다

    voice_packet_t pkt;
    if (transmitting || !packet_parse(data, (size_t)len, &pkt) || pkt.group != current_group) {
        return;
    }
    if (have_seq && pkt.seq == last_seq) {
        return;
    }
    have_seq = true;
    last_seq = pkt.seq;
    xQueueSend(rx_queue, data, 0);  // 가득 차면 버린다
    last_rx_tick = xTaskGetTickCount();
}

// 마이크를 항상 읽어 I2S에 오래된 소리가 쌓이지 않게 하고, PTT 중에만 전송한다
static void tx_task(void *arg)
{
    int16_t pcm[WALKIE_FRAME_SAMPLES];
    uint8_t adpcm[WALKIE_ADPCM_BYTES];
    uint8_t buf[PACKET_BYTES];
    adpcm_state_t enc = {0};
    uint16_t seq = 0;
    bool was_transmitting = false;

    for (;;) {
        if (audio_io_read(pcm, WALKIE_FRAME_SAMPLES) != WALKIE_FRAME_SAMPLES) {
            continue;
        }
        bool tx = transmitting;
        if (tx && !was_transmitting) {
            enc = (adpcm_state_t){0};
        }
        was_transmitting = tx;
        if (!tx) {
            continue;
        }

        voice_packet_t pkt = {.group = current_group, .seq = seq++, .state = enc, .payload = adpcm};
        adpcm_encode(&enc, pcm, WALKIE_FRAME_SAMPLES, adpcm);
        if (packet_build(buf, sizeof(buf), &pkt) == PACKET_BYTES) {
            // broadcast는 ACK/재전송이 없으므로 사본을 보내 손실을 줄인다. 실패해도 다음 프레임으로 넘어간다
            for (int i = 0; i < TX_COPIES; i++) {
                radio_send(buf, sizeof(buf));
            }
        }
    }
}

static void play_task(void *arg)
{
    uint8_t buf[PACKET_BYTES];
    int16_t pcm[WALKIE_FRAME_SAMPLES];

    for (;;) {
        // 지터 버퍼가 찰 때까지 대기. 짧게 끊긴 수신의 잔여 패킷은 버린다
        while (uxQueueMessagesWaiting(rx_queue) < PREBUFFER_FRAMES) {
            if (uxQueueMessagesWaiting(rx_queue) > 0 &&
                xTaskGetTickCount() - last_rx_tick > pdMS_TO_TICKS(RX_GAP_MS)) {
                xQueueReset(rx_queue);
            }
            vTaskDelay(pdMS_TO_TICKS(10));
        }

        // audio_io_write가 블로킹되며 20ms 주기로 재생 속도를 맞춘다.
        // 그룹이 바뀌면 빠져나가 지터 버퍼를 다시 채운다
        uint8_t group = current_group;
        bool first = true;
        uint16_t expected_seq = 0;
        while (group == current_group &&
               xQueueReceive(rx_queue, buf, pdMS_TO_TICKS(RX_GAP_MS)) == pdTRUE) {
            voice_packet_t pkt;
            if (!packet_parse(buf, sizeof(buf), &pkt) || pkt.group != group || transmitting) {
                continue;
            }
            int gap = first ? 0 : packet_seq_gap(expected_seq, pkt.seq);
            if (gap < 0) {
                continue;
            }
            first = false;
            expected_seq = pkt.seq + 1;

            // 빠진 프레임만큼 무음을 넣어 재생 여유(DMA에 쌓인 프레임)를 유지한다
            memset(pcm, 0, sizeof(pcm));
            for (int i = 0; i < gap; i++) {
                audio_io_write(pcm, WALKIE_FRAME_SAMPLES);
            }
            adpcm_state_t dec = pkt.state;
            adpcm_decode(&dec, pkt.payload, WALKIE_FRAME_SAMPLES, pcm);
            audio_io_write(pcm, WALKIE_FRAME_SAMPLES);
        }
    }
}

static uint8_t load_group(void)
{
    uint8_t group = 0;
    if (nvs_get_u8(nvs, "group", &group) != ESP_OK || group >= WALKIE_GROUP_COUNT) {
        group = 0;
    }
    return group;
}

static void save_group(uint8_t group)
{
    if (nvs_set_u8(nvs, "group", group) != ESP_OK || nvs_commit(nvs) != ESP_OK) {
        ESP_LOGW(TAG, "group save failed");
    }
}

static walkie_state_t current_state(void)
{
    if (transmitting) {
        return WALKIE_TX;
    }
    if (last_rx_tick != 0 && xTaskGetTickCount() - last_rx_tick < pdMS_TO_TICKS(RX_DISPLAY_MS)) {
        return WALKIE_RX;
    }
    return WALKIE_IDLE;
}

void app_main(void)
{
    rx_queue = xQueueCreate(RX_QUEUE_DEPTH, PACKET_BYTES);
    button_queue = xQueueCreate(8, sizeof(button_event_t));

    display_init();  // 실패해도 계속 진행
    ESP_ERROR_CHECK(audio_io_init());
    ESP_ERROR_CHECK(radio_init(on_radio_rx));  // NVS 초기화 포함
    ESP_ERROR_CHECK(nvs_open("walkie", NVS_READWRITE, &nvs));
    current_group = load_group();
    ESP_ERROR_CHECK(buttons_init(button_queue));

    xTaskCreate(tx_task, "tx", 4096, NULL, 6, NULL);
    xTaskCreate(play_task, "play", 4096, NULL, 6, NULL);

    ESP_LOGI(TAG, "ready: group %d, wifi channel %d", current_group + 1, WALKIE_WIFI_CHANNEL);
    walkie_state_t shown_state = WALKIE_IDLE;
    uint8_t shown_group = current_group;
    display_show(shown_group, shown_state);

    for (;;) {
        button_event_t ev;
        if (xQueueReceive(button_queue, &ev, pdMS_TO_TICKS(50)) == pdTRUE) {
            switch (ev) {
            case BTN_PTT_DOWN:
                transmitting = true;
                xQueueReset(rx_queue);
                break;
            case BTN_PTT_UP:
                transmitting = false;
                break;
            case BTN_GROUP:
                current_group = group_next(current_group);
                xQueueReset(rx_queue);
                save_group(current_group);
                ESP_LOGI(TAG, "group %d", current_group + 1);
                break;
            }
        }

        walkie_state_t state = current_state();
        if (state != shown_state || current_group != shown_group) {
            shown_state = state;
            shown_group = current_group;
            display_show(shown_group, shown_state);
        }
    }
}
