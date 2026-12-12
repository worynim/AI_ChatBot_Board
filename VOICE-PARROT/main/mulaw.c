#include "mulaw.h"

#define BIAS 0x84   // 132
#define CLIP 32635

uint8_t mulaw_encode(int16_t pcm)
{
    int32_t s = pcm;
    uint8_t sign = 0;
    if (s < 0) {
        s = -s;
        sign = 0x80;
    }
    if (s > CLIP) s = CLIP;
    s += BIAS;

    int exponent = 7;
    for (int32_t mask = 0x4000; exponent > 0 && !(s & mask); mask >>= 1) {
        exponent--;
    }
    int mantissa = (s >> (exponent + 3)) & 0x0F;
    return (uint8_t)~(sign | (exponent << 4) | mantissa);
}

int16_t mulaw_decode(uint8_t code)
{
    code = (uint8_t)~code;
    int exponent = (code >> 4) & 0x07;
    int mantissa = code & 0x0F;
    int32_t s = (((int32_t)mantissa << 3) + BIAS) << exponent;
    s -= BIAS;
    return (int16_t)((code & 0x80) ? -s : s);
}
