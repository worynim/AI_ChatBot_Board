#pragma once

#include <stdint.h>

// G.711 μ-law: 16bit PCM ↔ 8bit. 작은 소리는 촘촘하게, 큰 소리는 성기게 저장한다
uint8_t mulaw_encode(int16_t pcm);
int16_t mulaw_decode(uint8_t code);
