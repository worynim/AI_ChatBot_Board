#include "check.h"
#include "rec_buffer.h"
#include "waveform.h"

static void test_scale(void)
{
    CHECK(waveform_scale(0, 22) == 0);
    CHECK(waveform_scale(-5, 22) == 0);
    CHECK(waveform_scale(32767, 22) == 22);
    CHECK(waveform_scale(40000, 22) == 22);
    // 제곱근 눈금: 1/4 크기 소리가 절반 높이
    CHECK(waveform_scale(8192, 22) == 11);
    CHECK(waveform_scale(100, 22) >= 1);
}

static void test_columns(void)
{
    rec_buffer_t b;
    CHECK(rec_buffer_init(&b, 2, 40));  // 80샘플
    // 앞 20샘플 조용, 다음 20샘플 큰 소리, 그 뒤는 녹음 없음
    for (int i = 0; i < 20; i++) rec_buffer_append(&b, 0);
    for (int i = 0; i < 20; i++) rec_buffer_append(&b, (i % 2) ? 30000 : -30000);

    uint8_t h[8];
    size_t filled = waveform_columns(&b, 10, h, 8, 22);
    CHECK(filled == 4);
    CHECK(h[0] == 0 && h[1] == 0);
    CHECK(h[2] >= 20 && h[3] >= 20);
    CHECK(h[4] == 0 && h[7] == 0);
}

int main(void)
{
    test_scale();
    test_columns();
    CHECK_SUMMARY();
}
