#include "rec_buffer.h"

#include <stdlib.h>

#include "mulaw.h"

bool rec_buffer_init(rec_buffer_t *b, size_t max_chunks, size_t chunk_samples)
{
    b->chunks = calloc(max_chunks, sizeof(uint8_t *));
    b->chunk_count = 0;
    b->chunk_samples = chunk_samples;
    b->length = 0;
    if (!b->chunks) {
        return false;
    }
    while (b->chunk_count < max_chunks) {
        uint8_t *c = malloc(chunk_samples);
        if (!c) break;
        b->chunks[b->chunk_count++] = c;
    }
    return b->chunk_count > 0;
}

size_t rec_buffer_capacity(const rec_buffer_t *b)
{
    return b->chunk_count * b->chunk_samples;
}

void rec_buffer_clear(rec_buffer_t *b)
{
    b->length = 0;
}

bool rec_buffer_append(rec_buffer_t *b, int16_t pcm)
{
    if (b->length >= rec_buffer_capacity(b)) {
        return false;
    }
    b->chunks[b->length / b->chunk_samples][b->length % b->chunk_samples] = mulaw_encode(pcm);
    b->length++;
    return true;
}

int16_t rec_buffer_get(const rec_buffer_t *b, size_t i)
{
    return mulaw_decode(b->chunks[i / b->chunk_samples][i % b->chunk_samples]);
}

int32_t rec_buffer_peak(const rec_buffer_t *b, size_t start, size_t end)
{
    if (end > b->length) {
        end = b->length;
    }
    int32_t peak = 0;
    for (size_t i = start; i < end; i++) {
        int32_t v = rec_buffer_get(b, i);
        if (v < 0) v = -v;
        if (v > peak) peak = v;
    }
    return peak;
}
