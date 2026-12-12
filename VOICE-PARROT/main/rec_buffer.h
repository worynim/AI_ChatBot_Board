#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// 조각으로 나눈 μ-law 녹음 버퍼. 샘플 번호로 읽고 쓴다
typedef struct {
    uint8_t **chunks;
    size_t chunk_count;    // 실제로 잡은 조각 수
    size_t chunk_samples;  // 조각 하나의 샘플 수
    size_t length;         // 녹음된 샘플 수
} rec_buffer_t;

// 조각을 최대 max_chunks개 잡는다. 메모리가 모자라면 잡힌 만큼만 쓴다. 하나도 못 잡으면 false
bool rec_buffer_init(rec_buffer_t *b, size_t max_chunks, size_t chunk_samples);
size_t rec_buffer_capacity(const rec_buffer_t *b);

void rec_buffer_clear(rec_buffer_t *b);
// 가득 차면 넣지 않고 false
bool rec_buffer_append(rec_buffer_t *b, int16_t pcm);
// i < length
int16_t rec_buffer_get(const rec_buffer_t *b, size_t i);
// [start, end) 구간의 최대 |샘플|. end는 length로 자른다. 빈 구간이면 0
int32_t rec_buffer_peak(const rec_buffer_t *b, size_t start, size_t end);
