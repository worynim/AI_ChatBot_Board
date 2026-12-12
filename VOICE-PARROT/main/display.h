#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <esp_err.h>

#include "effects.h"

#define WAVE_COLS       128
#define WAVE_HALF_HEIGHT 17  // 파형 영역: 가운데 줄 위아래로 17픽셀

typedef enum { PARROT_READY, PARROT_RECORDING, PARROT_PLAYING } parrot_state_t;

typedef struct {
    parrot_state_t state;
    effect_t effect;              // 화면 가운데에 크게 보여줄 효과
    uint16_t tenths;              // 표시할 시간 (0.1초 단위)
    const uint8_t *heights;       // WAVE_COLS개, 0..WAVE_HALF_HEIGHT
    size_t filled_cols;           // 녹음이 있는 열 수. 나머지는 점선(남은 녹음 시간)
    int cursor_col;               // 재생 중인 원본 위치 (없으면 -1)
} parrot_view_t;

// 쉬는 동안 보여줄 앵무새 얼굴
typedef struct {
    effect_t effect;    // 왼쪽 위에 작게 보여줄 지금 효과
    bool eyes_closed;   // 눈 깜빡임
    int look;           // 눈동자 방향: -1 왼쪽, 0 가운데, 1 오른쪽
} parrot_face_t;

// 실패해도 abort하지 않고 에러를 반환한다 (화면 없이도 동작)
esp_err_t display_init(void);

// init 실패 시 아무것도 하지 않는다 (아래 함수 모두)
void display_show(const parrot_view_t *v);
void display_show_face(const parrot_face_t *f);
void display_set_power(bool on);  // 절전할 때 화면을 끈다
