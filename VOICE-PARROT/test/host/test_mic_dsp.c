#include "check.h"
#include "mic_dsp.h"

#define N 320

static void test_dc_removed(void)
{
    mic_dsp_t d;
    int32_t raw[N];
    int16_t out[N];
    mic_dsp_init(&d);
    for (int i = 0; i < N; i++) raw[i] = 1000 << 14;
    for (int block = 0; block < 10; block++) {
        mic_dsp_process(&d, raw, out, N);
    }
    long sum = 0;
    for (int i = 0; i < N; i++) sum += out[i];
    long mean = sum / N;
    CHECK(mean < 50 && mean > -50);
}

static void test_no_overflow(void)
{
    mic_dsp_t d;
    int32_t raw[N];
    int16_t out[N];
    mic_dsp_init(&d);
    for (int i = 0; i < N; i++) raw[i] = (i / 8) % 2 ? (1 << 30) : -(1 << 30);
    for (int block = 0; block < 10; block++) {
        mic_dsp_process(&d, raw, out, N);
    }
    // 클램프가 없으면 큰 값이 int16로 잘리며 부호가 뒤집힌다
    for (int i = 4; i < N; i += 8) {
        CHECK((raw[i] > 0) == (out[i] > 0));
    }
}

static void test_gain_bounded(void)
{
    mic_dsp_t d;
    int32_t loud[N], quiet[N];
    int16_t out[N];
    mic_dsp_init(&d);
    for (int i = 0; i < N; i++) {
        loud[i] = (i % 2) ? (1 << 30) : -(1 << 30);
        quiet[i] = (i % 2) ? (1 << 14) : -(1 << 14);
    }
    for (int block = 0; block < 50; block++) {
        mic_dsp_process(&d, loud, out, N);
        CHECK(d.gain_q12 >= 512 && d.gain_q12 <= 12288);
    }
    for (int block = 0; block < 50; block++) {
        mic_dsp_process(&d, quiet, out, N);
        CHECK(d.gain_q12 >= 512 && d.gain_q12 <= 12288);
    }
}

// 조용한 구간에서 게인이 최대까지 오른 뒤 큰 소리가 시작돼도 첫 프레임이 클리핑되지 않아야 한다
static void test_onset_not_clipped(void)
{
    mic_dsp_t d;
    int32_t raw[N];
    int16_t out[N];
    mic_dsp_init(&d);
    for (int i = 0; i < N; i++) raw[i] = (i / 8) % 2 ? (100 << 14) : -(100 << 14);
    for (int block = 0; block < 50; block++) {
        mic_dsp_process(&d, raw, out, N);
    }
    for (int i = 0; i < N; i++) raw[i] = (i / 8) % 2 ? (16000 << 14) : -(16000 << 14);
    mic_dsp_process(&d, raw, out, N);
    int peak = 0;
    for (int i = 0; i < N; i++) {
        int m = out[i] < 0 ? -out[i] : out[i];
        if (m > peak) peak = m;
    }
    CHECK(peak < 32767);
}

// 조용할 때 잡음을 과하게 키우지 않도록 최대 게인은 3배
static void test_gain_max_3x(void)
{
    mic_dsp_t d;
    int32_t raw[N];
    int16_t out[N];
    mic_dsp_init(&d);
    for (int i = 0; i < N; i++) raw[i] = (i % 2) ? (1 << 14) : -(1 << 14);
    for (int block = 0; block < 100; block++) {
        mic_dsp_process(&d, raw, out, N);
    }
    CHECK(d.gain_q12 > 12000 && d.gain_q12 <= 12288);  // 정수 평활로 상한 바로 아래에 수렴
}

// INMP441 최대 입력(>>14 후 약 131071)에서도 최소 게인으로 16bit 안에 들어와야 한다
static void test_full_scale_not_clipped(void)
{
    mic_dsp_t d;
    int32_t raw[N];
    int16_t out[N];
    mic_dsp_init(&d);
    for (int i = 0; i < N; i++) raw[i] = (i / 8) % 2 ? 0x7FFFC000 : -0x7FFFC000;
    int peak = 0;
    for (int block = 0; block < 10; block++) {
        mic_dsp_process(&d, raw, out, N);
        for (int i = 0; i < N; i++) {
            int m = out[i] < 0 ? -out[i] : out[i];
            if (m > peak) peak = m;
        }
    }
    CHECK(peak < 32767);
}

// 실기기 로그에서 가져온 원본 샘플. A는 bit 8이 데이터 LSB, B는 1비트 일찍 읽혀 bit 8이 항상 0
static const int32_t RAW_ALIGNED[] = {
    (int32_t)0xfafb16ff, (int32_t)0xfb5883ff, (int32_t)0xf99344ff, (int32_t)0x0990e6ff,
    (int32_t)0xf50b3cff, (int32_t)0x04c093ff, (int32_t)0x00ae48ff, (int32_t)0xfd5ebcff,
};
static const int32_t RAW_EARLY[] = {
    (int32_t)0xf5e7be7f, (int32_t)0xfc783a7f, (int32_t)0x0403847f, (int32_t)0x0a47727f,
    (int32_t)0x0b94147f, (int32_t)0x02495a7f, (int32_t)0xfb43a27f, (int32_t)0xf73f5a7f,
};

static void test_shift_detect_aligned(void)
{
    CHECK(!mic_dsp_shifted_early(RAW_ALIGNED, 8));
}

static void test_shift_detect_early(void)
{
    CHECK(mic_dsp_shifted_early(RAW_EARLY, 8));
}

static void test_shift_detect_silent(void)
{
    // 마이크가 아직 기동 중이거나 없어서 값이 변하지 않으면 판단하지 않는다
    int32_t zeros[N] = {0};
    int32_t same[N];
    for (int i = 0; i < N; i++) same[i] = 0x1234007f;
    CHECK(!mic_dsp_shifted_early(zeros, N));
    CHECK(!mic_dsp_shifted_early(same, N));
}

int main(void)
{
    test_dc_removed();
    test_no_overflow();
    test_gain_bounded();
    test_onset_not_clipped();
    test_gain_max_3x();
    test_full_scale_not_clipped();
    test_shift_detect_aligned();
    test_shift_detect_early();
    test_shift_detect_silent();
    CHECK_SUMMARY();
}
