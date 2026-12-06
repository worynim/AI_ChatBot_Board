#include "buttons.h"

#include <driver/gpio.h>
#include <freertos/task.h>

#include "board_config.h"
#include "debounce.h"

#define POLL_MS 10

static QueueHandle_t event_queue;

static void send_event(button_event_t ev)
{
    xQueueSend(event_queue, &ev, 0);
}

static void poll_task(void *arg)
{
    debounce_t ptt = {0}, group = {0};
    for (;;) {
        // 버튼은 GND로 연결되어 누르면 LOW
        debounce_event_t e = debounce_update(&ptt, gpio_get_level(BUTTON1_GPIO) == 0);
        if (e == DEBOUNCE_PRESSED) send_event(BTN_PTT_DOWN);
        if (e == DEBOUNCE_RELEASED) send_event(BTN_PTT_UP);

        if (debounce_update(&group, gpio_get_level(BUTTON2_GPIO) == 0) == DEBOUNCE_PRESSED) {
            send_event(BTN_GROUP);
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
