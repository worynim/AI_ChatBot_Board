#pragma once

#include <driver/gpio.h>

// ESP32-C3 SuperMini 핀 배치 (POCKET-ESP-AI-PROJECT 하드웨어와 동일)

// I2S: INMP441(마이크)와 MAX98357A(앰프)가 BCLK/WS를 공유한다.
// 클럭을 공유하므로 입력/출력 샘플레이트는 반드시 같아야 한다.
#define AUDIO_I2S_GPIO_BCLK GPIO_NUM_2  // 스트래핑 핀
#define AUDIO_I2S_GPIO_WS   GPIO_NUM_3
#define AUDIO_I2S_GPIO_DOUT GPIO_NUM_1  // -> MAX98357A DIN
#define AUDIO_I2S_GPIO_DIN  GPIO_NUM_8  // <- INMP441 SD (스트래핑 핀, 일부 보드는 온보드 LED 연결)

// OLED SSD1306 128x64 (I2C, 주소 0x3C, 180도 회전 장착)
#define DISPLAY_SDA_PIN  GPIO_NUM_10
#define DISPLAY_SCL_PIN  GPIO_NUM_9
#define DISPLAY_WIDTH    128
#define DISPLAY_HEIGHT   64
#define DISPLAY_MIRROR_X true
#define DISPLAY_MIRROR_Y true

// 버튼: 한쪽은 GPIO, 반대쪽은 GND (내부 풀업, 누르면 LOW)
#define BUTTON1_GPIO GPIO_NUM_0  // 누르고 있는 동안 녹음
#define BUTTON2_GPIO GPIO_NUM_4  // 짧게: 다음 효과, 길게(600ms): 이전 효과. 바꾸고 바로 재생
