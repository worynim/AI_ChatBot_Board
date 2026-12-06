#pragma once

#include <stdint.h>

#include <esp_err.h>

typedef enum { WALKIE_IDLE, WALKIE_TX, WALKIE_RX } walkie_state_t;

// 실패해도 abort하지 않고 에러를 반환한다 (화면 없이도 무전기는 동작)
esp_err_t display_init(void);

// group: 0..7, 화면에는 1..8로 표시. init 실패 시 아무것도 하지 않는다
void display_show(uint8_t group, walkie_state_t state);
