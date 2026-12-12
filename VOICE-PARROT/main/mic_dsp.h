#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// INMP441 32bit 슬롯(24bit 데이터) → 16bit PCM 변환, DC 제거, AGC
// (POCKET-ESP-AI-PROJECT PocketAudioCodec::Read 로직)
typedef struct {
    int32_t prev_in;
    int32_t prev_out;
    int32_t gain_q12;  // 4096 = 1.0x
} mic_dsp_t;

void mic_dsp_init(mic_dsp_t *d);
void mic_dsp_process(mic_dsp_t *d, const int32_t *raw, int16_t *out, size_t n);

// 원본 샘플이 1비트 일찍 읽혔는지 판단한다. 정상이면 bit 8이 24bit 데이터의 LSB라 0과 1이 섞인다.
// 1비트 일찍 읽히면 LSB가 bit 9로 올라가 부호 비트가 잘리고 bit 8은 항상 0이다.
// 값이 변하지 않으면(무음, 기동 중) false
bool mic_dsp_shifted_early(const int32_t *raw, size_t n);
