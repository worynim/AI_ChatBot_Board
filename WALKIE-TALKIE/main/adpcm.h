#pragma once

#include <stddef.h>
#include <stdint.h>

// IMA-ADPCM (4bit/샘플)
typedef struct {
    int16_t predictor;
    uint8_t step_index;  // 0..88
} adpcm_state_t;

// n은 짝수. out: n/2 바이트, 첫 샘플이 하위 니블
void adpcm_encode(adpcm_state_t *st, const int16_t *pcm, size_t n, uint8_t *out);
// n: 샘플 수 (짝수)
void adpcm_decode(adpcm_state_t *st, const uint8_t *in, size_t n, int16_t *pcm);
