#include "check.h"
#include "mulaw.h"
#include "rec_buffer.h"

static void test_append_and_get_across_chunks(void)
{
    rec_buffer_t b;
    CHECK(rec_buffer_init(&b, 3, 100));
    CHECK(rec_buffer_capacity(&b) == 300);
    for (int i = 0; i < 300; i++) {
        CHECK(rec_buffer_append(&b, (int16_t)(i * 100 - 15000)));
    }
    CHECK(b.length == 300);
    CHECK(!rec_buffer_append(&b, 0));  // 가득 참
    CHECK(b.length == 300);
    for (int i = 0; i < 300; i++) {
        int16_t want = mulaw_decode(mulaw_encode((int16_t)(i * 100 - 15000)));
        CHECK(rec_buffer_get(&b, (size_t)i) == want);
    }
}

static void test_clear(void)
{
    rec_buffer_t b;
    CHECK(rec_buffer_init(&b, 1, 10));
    rec_buffer_append(&b, 1000);
    rec_buffer_clear(&b);
    CHECK(b.length == 0);
    CHECK(rec_buffer_append(&b, -1000));
    CHECK(rec_buffer_get(&b, 0) < 0);
}

static void test_peak(void)
{
    rec_buffer_t b;
    CHECK(rec_buffer_init(&b, 2, 4));
    const int16_t in[] = {100, -2000, 500, 8000, -12000, 300};
    for (int i = 0; i < 6; i++) {
        rec_buffer_append(&b, in[i]);
    }
    int32_t neg = -mulaw_decode(mulaw_encode(-12000));
    CHECK(rec_buffer_peak(&b, 0, 6) == neg);                                   // 음수 최대
    CHECK(rec_buffer_peak(&b, 0, 4) == mulaw_decode(mulaw_encode(8000)));      // 구간 일부
    CHECK(rec_buffer_peak(&b, 5, 100) == mulaw_decode(mulaw_encode(300)));     // end가 length 초과
    CHECK(rec_buffer_peak(&b, 3, 3) == 0);                                     // 빈 구간
}

int main(void)
{
    test_append_and_get_across_chunks();
    test_clear();
    test_peak();
    CHECK_SUMMARY();
}
