#pragma once

#include <esp_err.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

typedef enum {
    BTN_REC_DOWN,  // GPIO0 누름: 녹음 시작
    BTN_REC_UP,    // GPIO0 뗌: 녹음 끝, 재생
    BTN_EFFECT_NEXT,  // GPIO4 짧게 누르고 뗌: 다음 효과로 바꾸고 바로 재생
    BTN_EFFECT_PREV,  // GPIO4를 600ms 누르고 있는 순간: 이전 효과로 바꾸고 바로 재생 (뗄 때는 아무것도 안 함)
} button_event_t;

// 10ms 주기 폴링 태스크를 시작한다. events: button_event_t 큐
esp_err_t buttons_init(QueueHandle_t events);
