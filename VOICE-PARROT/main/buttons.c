#include "buttons.h"

#include <driver/gpio.h>
#include <freertos/task.h>

#include "board_config.h"
#include "debounce.h"

#define POLL_MS       10
#define LONG_PRESS_MS 600

static QueueHandle_t event_queue;

static void send_event(button_event_t ev)
{
    xQueueSend(event_queue, &ev, 0);
}

static void poll_task(void *arg)
{
    debounce_t rec = {0}, effect = {0};
    int effect_held_ms = 0;
    bool long_sent = false;  // 이번 누름에서 길게 누름 이벤트를 이미 보냈음
    for (;;) {
        // 버튼은 GND로 연결되어 누르면 LOW
        debounce_event_t e = debounce_update(&rec, gpio_get_level(BUTTON1_GPIO) == 0);
        if (e == DEBOUNCE_PRESSED) send_event(BTN_REC_DOWN);
        if (e == DEBOUNCE_RELEASED) send_event(BTN_REC_UP);

        e = debounce_update(&effect, gpio_get_level(BUTTON2_GPIO) == 0);
        if (e == DEBOUNCE_PRESSED) {
            effect_held_ms = 0;
            long_sent = false;
        } else if (effect.stable && !long_sent && (effect_held_ms += POLL_MS) >= LONG_PRESS_MS) {
            send_event(BTN_EFFECT_PREV);
            long_sent = true;
        } else if (e == DEBOUNCE_RELEASED && !long_sent) {
            send_event(BTN_EFFECT_NEXT);
        }
        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
    }
}

esp_err_t buttons_init(QueueHandle_t events)
{
    event_queue = events;
    gpio_config_t cfg = {
        .pin_bit_mask = (1ULL << BUTTON1_GPIO) | (1ULL << BUTTON2_GPIO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    esp_err_t err = gpio_config(&cfg);
    if (err != ESP_OK) {
        return err;
    }
    return xTaskCreate(poll_task, "buttons", 2048, NULL, 5, NULL) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}
