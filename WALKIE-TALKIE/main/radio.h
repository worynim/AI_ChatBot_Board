#pragma once

#include <stddef.h>
#include <stdint.h>

#include <esp_err.h>

// Wi-Fi 태스크 컨텍스트에서 호출된다. 오래 걸리는 작업 금지
typedef void (*radio_rx_cb_t)(const uint8_t *data, int len);

// NVS 초기화 포함. STA 모드(AP 미연결), WALKIE_WIFI_CHANNEL 고정, broadcast peer 등록
esp_err_t radio_init(radio_rx_cb_t cb);

// FF:FF:FF:FF:FF:FF로 전송 (ACK/재전송 없음)
esp_err_t radio_send(const uint8_t *data, size_t len);
