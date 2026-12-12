#include "waveform.h"

// 정수 제곱근 (내림)
static uint32_t isqrt(uint32_t v)
{
    uint32_t r = 0;
    for (uint32_t bit = 1u << 30; bit; bit >>= 2) {
        if (v >= r + bit) {
            v -= r + bit;
            r = (r >> 1) + bit;
        } else {
            r >>= 1;
        }
    }
    return r;
}

uint8_t waveform_scale(int32_t peak, uint8_t max_height)
{
    if (peak <= 0) return 0;
    if (peak > 32767) peak = 32767;
    // sqrt(32767) ≈ 181
    uint32_t h = (isqrt((uint32_t)peak) * max_height + 90) / 181;
    return (uint8_t)(h > max_height ? max_height : h);
}

size_t waveform_columns(const rec_buffer_t *b, size_t samples_per_col, uint8_t *heights, size_t cols,
                        uint8_t max_height)
{
    size_t filled = 0;
    for (size_t c = 0; c < cols; c++) {
        size_t start = c * samples_per_col;
        int32_t peak = 0;
        // 화면 갱신이 오래 걸리지 않도록 4샘플마다 하나만 본다
        for (size_t i = start; i < start + samples_per_col && i < b->length; i += 4) {
            int32_t s = rec_buffer_get(b, i);
            if (s < 0) s = -s;
            if (s > peak) peak = s;
        }
        heights[c] = waveform_scale(peak, max_height);
        if (start < b->length) filled = c + 1;
    }
    return filled;
}
