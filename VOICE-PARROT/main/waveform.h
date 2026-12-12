#pragma once

#include <stddef.h>
#include <stdint.h>

#include "rec_buffer.h"

// 녹음을 화면 열 단위로 나눠 열마다 최대 진폭(0..max_height)을 구한다.
// 각 열은 samples_per_col개 샘플을 맡고, 녹음 범위 밖은 0. 반환: 값이 있는 열 수
size_t waveform_columns(const rec_buffer_t *b, size_t samples_per_col, uint8_t *heights, size_t cols,
                        uint8_t max_height);

// 진폭 0..32767을 0..max_height로. 작은 소리도 보이게 제곱근 눈금을 쓴다
uint8_t waveform_scale(int32_t peak, uint8_t max_height);
