#include <math.h>
#include <string.h>

#include "adpcm.h"
#include "check.h"
#include "walkie_config.h"

static void sine(int16_t *pcm, size_t n, double amp)
{
    for (size_t i = 0; i < n; i++) {
        pcm[i] = (int16_t)(amp * sin(2 * M_PI * 1000.0 * i / WALKIE_SAMPLE_RATE));
    }
}

static void test_frame_size(void)
{
    int16_t pcm[WALKIE_FRAME_SAMPLES];
    uint8_t out[WALKIE_ADPCM_BYTES + 1];
    adpcm_state_t st = {0};
    sine(pcm, WALKIE_FRAME_SAMPLES, 8000);
    out[WALKIE_ADPCM_BYTES] = 0xA5;
    adpcm_encode(&st, pcm, WALKIE_FRAME_SAMPLES, out);
    CHECK(out[WALKIE_ADPCM_BYTES] == 0xA5);
}

static void test_sine_roundtrip(void)
{
    int16_t pcm[WALKIE_FRAME_SAMPLES], dec[WALKIE_FRAME_SAMPLES];
    uint8_t enc[WALKIE_ADPCM_BYTES];
    adpcm_state_t es = {0}, ds = {0};
    sine(pcm, WALKIE_FRAME_SAMPLES, 8000);
    adpcm_encode(&es, pcm, WALKIE_FRAME_SAMPLES, enc);
    adpcm_decode(&ds, enc, WALKIE_FRAME_SAMPLES, dec);

    double sig = 0, noise = 0;
    for (size_t i = 32; i < WALKIE_FRAME_SAMPLES; i++) {
        double e = (double)pcm[i] - dec[i];
        sig += (double)pcm[i] * pcm[i];
        noise += e * e;
    }
    CHECK(10 * log10(sig / (noise + 1e-9)) >= 20.0);
}

static void test_silence(void)
{
    int16_t pcm[WALKIE_FRAME_SAMPLES] = {0}, dec[WALKIE_FRAME_SAMPLES];
    uint8_t enc[WALKIE_ADPCM_BYTES];
    adpcm_state_t es = {0}, ds = {0};
    adpcm_encode(&es, pcm, WALKIE_FRAME_SAMPLES, enc);
    adpcm_decode(&ds, enc, WALKIE_FRAME_SAMPLES, dec);
    for (size_t i = 0; i < WALKIE_FRAME_SAMPLES; i++) {
        CHECK(dec[i] <= 16 && dec[i] >= -16);
    }
}

static void test_clamp(void)
{
    int16_t pcm[WALKIE_FRAME_SAMPLES], dec[WALKIE_FRAME_SAMPLES];
    uint8_t enc[WALKIE_ADPCM_BYTES];
    adpcm_state_t es = {0}, ds = {0};
    for (size_t i = 0; i < WALKIE_FRAME_SAMPLES; i++) {
        pcm[i] = (i / 16) % 2 ? 32767 : -32767;
    }
    for (int r = 0; r < 4; r++) {
        adpcm_encode(&es, pcm, WALKIE_FRAME_SAMPLES, enc);
        adpcm_decode(&ds, enc, WALKIE_FRAME_SAMPLES, dec);
        CHECK(es.step_index <= 88);
        CHECK(ds.step_index <= 88);
    }
}

int main(void)
{
    test_frame_size();
    test_sine_roundtrip();
    test_silence();
    test_clamp();
    CHECK_SUMMARY();
}
