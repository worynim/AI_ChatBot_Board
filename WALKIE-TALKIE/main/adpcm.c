#include "adpcm.h"

static const int16_t step_table[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
    50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230,
    253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963,
    1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327,
    3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442,
    11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794,
    32767,
};

static const int8_t index_table[16] = {
    -1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8,
};

// 니블 하나를 적용해 상태를 갱신하고 복원된 샘플을 반환한다.
static int16_t apply_nibble(adpcm_state_t *st, uint8_t nibble)
{
    int step = step_table[st->step_index];
    int diff = step >> 3;
    if (nibble & 4) diff += step;
    if (nibble & 2) diff += step >> 1;
    if (nibble & 1) diff += step >> 2;

    int pred = st->predictor + ((nibble & 8) ? -diff : diff);
    if (pred > INT16_MAX) pred = INT16_MAX;
    if (pred < INT16_MIN) pred = INT16_MIN;
    st->predictor = (int16_t)pred;

    int index = st->step_index + index_table[nibble];
    if (index < 0) index = 0;
    if (index > 88) index = 88;
    st->step_index = (uint8_t)index;
    return st->predictor;
}

static uint8_t encode_sample(adpcm_state_t *st, int16_t sample)
{
    int step = step_table[st->step_index];
    int diff = sample - st->predictor;
    uint8_t nibble = 0;
    if (diff < 0) {
        nibble = 8;
        diff = -diff;
    }
    if (diff >= step) { nibble |= 4; diff -= step; }
    step >>= 1;
    if (diff >= step) { nibble |= 2; diff -= step; }
    step >>= 1;
    if (diff >= step) { nibble |= 1; }

    apply_nibble(st, nibble);  // 디코더와 같은 방식으로 상태를 갱신한다
    return nibble;
}

void adpcm_encode(adpcm_state_t *st, const int16_t *pcm, size_t n, uint8_t *out)
{
    for (size_t i = 0; i + 1 < n; i += 2) {
        uint8_t lo = encode_sample(st, pcm[i]);
        uint8_t hi = encode_sample(st, pcm[i + 1]);
        out[i / 2] = (uint8_t)(lo | (hi << 4));
    }
}

void adpcm_decode(adpcm_state_t *st, const uint8_t *in, size_t n, int16_t *pcm)
{
    for (size_t i = 0; i + 1 < n; i += 2) {
        pcm[i] = apply_nibble(st, in[i / 2] & 0x0F);
        pcm[i + 1] = apply_nibble(st, in[i / 2] >> 4);
    }
}
