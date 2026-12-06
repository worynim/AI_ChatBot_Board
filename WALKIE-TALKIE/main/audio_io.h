#pragma once

#include <stddef.h>
#include <stdint.h>

#include <esp_err.h>

// INMP441(입력) + MAX98357A(출력) I2S full-duplex, WALKIE_SAMPLE_RATE 모노
esp_err_t audio_io_init(void);

// 블로킹. mic_dsp 적용 후 16bit PCM. n ≤ WALKIE_FRAME_SAMPLES. 읽은 샘플 수 반환
int audio_io_read(int16_t *pcm, size_t n);

// 블로킹. 볼륨 적용 후 32bit 슬롯으로 출력. n ≤ WALKIE_FRAME_SAMPLES. 쓴 샘플 수 반환
int audio_io_write(const int16_t *pcm, size_t n);
