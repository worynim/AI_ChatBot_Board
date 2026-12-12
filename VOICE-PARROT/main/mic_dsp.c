#include "mic_dsp.h"

#define HPF_COEF_Q15   32604  // DC/저역 잡음 제거
#define TARGET_PEAK    14000  // 약 -7.4 dBFS
#define GAIN_MIN_Q12   512    // 0.125x: INMP441 최대 입력(약 131071)도 16bit 안에 들어온다
#define GAIN_MAX_Q12   12288  // 3x

void mic_dsp_init(mic_dsp_t *d)
{
    d->prev_in = 0;
    d->prev_out = 0;
    d->gain_q12 = 4096;
}

void mic_dsp_process(mic_dsp_t *d, const int32_t *raw, int16_t *out, size_t n)
{
    int32_t peak = 1;

    // 1차: 고역통과 후 out에 임시 저장할 수 없으므로(16bit) 피크만 먼저 구한다
    int32_t prev_in = d->prev_in, prev_out = d->prev_out;
    for (size_t i = 0; i < n; i++) {
        int32_t in = raw[i] >> 14;
        int32_t hp = in - prev_in + (int32_t)(((int64_t)prev_out * HPF_COEF_Q15) >> 15);
        prev_in = in;
        prev_out = hp;
        int32_t mag = hp < 0 ? -hp : hp;
        if (mag > peak) peak = mag;
    }

    // 클리핑을 막도록 줄일 때는 즉시 줄이고, 조용하면 천천히 키운다
    int32_t target = (int32_t)(((int64_t)TARGET_PEAK << 12) / peak);
    if (target < GAIN_MIN_Q12) target = GAIN_MIN_Q12;
    if (target > GAIN_MAX_Q12) target = GAIN_MAX_Q12;
    if (target < d->gain_q12) {
        d->gain_q12 = target;
    } else {
        d->gain_q12 = (d->gain_q12 * 7 + target) / 8;
    }

    // 2차: 같은 필터를 다시 계산하며 게인 적용
    for (size_t i = 0; i < n; i++) {
        int32_t in = raw[i] >> 14;
        int32_t hp = in - d->prev_in + (int32_t)(((int64_t)d->prev_out * HPF_COEF_Q15) >> 15);
        d->prev_in = in;
        d->prev_out = hp;
        int64_t amp = ((int64_t)hp * d->gain_q12) >> 12;
        if (amp > INT16_MAX) amp = INT16_MAX;
        if (amp < INT16_MIN) amp = INT16_MIN;
        out[i] = (int16_t)amp;
    }
}

bool mic_dsp_shifted_early(const int32_t *raw, size_t n)
{
    uint32_t seen_one = 0, seen_zero = 0;
    for (size_t i = 0; i < n; i++) {
        seen_one |= (uint32_t)raw[i];
        seen_zero |= ~(uint32_t)raw[i];
    }
    bool bit9_varies = (seen_one & seen_zero & (1u << 9)) != 0;
    return bit9_varies && !(seen_one & (1u << 8));
}
