#pragma once

#include <esp_err.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

typedef enum {
    BTN_PTT_DOWN,  // GPIO0 누름
    BTN_PTT_UP,    // GPIO0 뗌
    BTN_GROUP,     // GPIO4 누른 순간
} button_event_t;

// 10ms 주기 폴링 태스크를 시작한다. events: button_event_t 큐
esp_err_t buttons_init(QueueHandle_t events);
