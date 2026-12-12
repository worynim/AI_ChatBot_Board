#pragma once

#include <stddef.h>
#include <stdint.h>

#include <esp_err.h>

// INMP441(입력) + MAX98357A(출력) I2S full-duplex, PARROT_SAMPLE_RATE 모노
esp_err_t audio_io_init(void);

// 블로킹. mic_dsp 적용 후 16bit PCM. n ≤ PARROT_FRAME_SAMPLES. 읽은 샘플 수 반환
int audio_io_read(int16_t *pcm, size_t n);

// 블로킹. 볼륨 적용 후 32bit 슬롯으로 출력. n ≤ PARROT_FRAME_SAMPLES. 쓴 샘플 수 반환
int audio_io_write(const int16_t *pcm, size_t n);

// 절전용으로 I2S를 멈추고 다시 켠다. 멈추기 전에 읽기/쓰기 중인 태스크가 없어야 한다
// (읽는 중에 멈추면 드라이버가 그 읽기가 끝나기를 기다리며 멈춘다)
esp_err_t audio_io_suspend(void);
esp_err_t audio_io_resume(void);
