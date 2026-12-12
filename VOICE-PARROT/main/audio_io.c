#include "audio_io.h"

#include <driver/i2s_std.h>
#include <esp_log.h>
#include <freertos/FreeRTOS.h>

#include "board_config.h"
#include "mic_dsp.h"
#include "parrot_config.h"

static const char *TAG = "audio_io";

// (볼륨/100)^2 * 65536: 16bit 샘플을 32bit 슬롯으로 올리는 배율
#define VOLUME_FACTOR (PARROT_SPEAKER_VOLUME * PARROT_SPEAKER_VOLUME * 65536 / 10000)
#define MIC_STARTUP_FRAMES 20  // 400ms: 마이크 기동 시간이 지난 뒤의 마지막 프레임으로 정렬을 판별한다

static i2s_chan_handle_t tx_handle;
static i2s_chan_handle_t rx_handle;
static mic_dsp_t mic_dsp;
static int32_t rx_buf[PARROT_FRAME_SAMPLES];
static int32_t tx_buf[PARROT_FRAME_SAMPLES];

esp_err_t audio_io_init(void)
{
    // C3는 I2S 컨트롤러가 1개라서 TX/RX가 BCLK/WS를 공유한다
    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    chan_cfg.dma_desc_num = 4;
    chan_cfg.dma_frame_num = PARROT_FRAME_SAMPLES;
    chan_cfg.auto_clear_after_cb = true;  // 쓰지 않는 동안 무음 출력
    esp_err_t err = i2s_new_channel(&chan_cfg, &tx_handle, &rx_handle);
    if (err != ESP_OK) {
        return err;
    }

    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(PARROT_SAMPLE_RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = AUDIO_I2S_GPIO_BCLK,
            .ws = AUDIO_I2S_GPIO_WS,
            .dout = AUDIO_I2S_GPIO_DOUT,
            .din = AUDIO_I2S_GPIO_DIN,
        },
    };
    std_cfg.slot_cfg.slot_mask = I2S_STD_SLOT_LEFT;  // INMP441 L/R = GND

    if ((err = i2s_channel_init_std_mode(tx_handle, &std_cfg)) != ESP_OK ||
        (err = i2s_channel_init_std_mode(rx_handle, &std_cfg)) != ESP_OK ||
        (err = i2s_channel_enable(tx_handle)) != ESP_OK ||
        (err = i2s_channel_enable(rx_handle)) != ESP_OK) {
        ESP_LOGE(TAG, "I2S init failed: %s", esp_err_to_name(err));
        return err;
    }

    // 일부 INMP441 호환 모듈은 데이터를 1비트 일찍 내보낸다. 마이크 기동(약 260ms) 후 샘플로 판별해
    // 수신 쪽만 1비트 지연(Philips) 없이 읽도록 바꾼다
    size_t bytes = 0;
    for (int i = 0; i < MIC_STARTUP_FRAMES; i++) {
        if ((err = i2s_channel_read(rx_handle, rx_buf, sizeof(rx_buf), &bytes, portMAX_DELAY)) != ESP_OK) {
            return err;
        }
    }
    if (mic_dsp_shifted_early(rx_buf, bytes / sizeof(int32_t))) {
        std_cfg.slot_cfg.bit_shift = false;
        if ((err = i2s_channel_disable(rx_handle)) != ESP_OK ||
            (err = i2s_channel_reconfig_std_slot(rx_handle, &std_cfg.slot_cfg)) != ESP_OK ||
            (err = i2s_channel_enable(rx_handle)) != ESP_OK) {
            ESP_LOGE(TAG, "mic realign failed: %s", esp_err_to_name(err));
            return err;
        }
        ESP_LOGW(TAG, "mic data 1 bit early: RX bit shift off");
    }

    mic_dsp_init(&mic_dsp);
    return ESP_OK;
}

int audio_io_read(int16_t *pcm, size_t n)
{
    if (n > PARROT_FRAME_SAMPLES) {
        n = PARROT_FRAME_SAMPLES;
    }
    size_t bytes = 0;
    if (i2s_channel_read(rx_handle, rx_buf, n * sizeof(int32_t), &bytes, portMAX_DELAY) != ESP_OK) {
        return 0;
    }
    size_t count = bytes / sizeof(int32_t);
    mic_dsp_process(&mic_dsp, rx_buf, pcm, count);
    return (int)count;
}

esp_err_t audio_io_suspend(void)
{
    // RX는 TX 클럭을 따르는 slave라서 RX를 먼저 멈춘다
    esp_err_t err = i2s_channel_disable(rx_handle);
    return err == ESP_OK ? i2s_channel_disable(tx_handle) : err;
}

esp_err_t audio_io_resume(void)
{
    // 비트 정렬 판별은 다시 하지 않는다 (설정은 멈추기 전 그대로 남아 있다)
    esp_err_t err = i2s_channel_enable(tx_handle);
    return err == ESP_OK ? i2s_channel_enable(rx_handle) : err;
}

int audio_io_write(const int16_t *pcm, size_t n)
{
    if (n > PARROT_FRAME_SAMPLES) {
        n = PARROT_FRAME_SAMPLES;
    }
    for (size_t i = 0; i < n; i++) {
        tx_buf[i] = (int32_t)pcm[i] * VOLUME_FACTOR;
    }
    size_t bytes = 0;
    if (i2s_channel_write(tx_handle, tx_buf, n * sizeof(int32_t), &bytes, portMAX_DELAY) != ESP_OK) {
        return 0;
    }
    return (int)(bytes / sizeof(int32_t));
}
