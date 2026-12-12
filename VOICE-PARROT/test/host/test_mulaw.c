#include <stdlib.h>

#include "check.h"
#include "mulaw.h"

// 알려진 G.711 값
static void test_known_codes(void)
{
    CHECK(mulaw_encode(0) == 0xFF);
    CHECK(mulaw_encode(-1) == 0x7F);
    CHECK(mulaw_encode(32767) == 0x80);
    CHECK(mulaw_encode(-32768) == 0x00);
    CHECK(mulaw_decode(0xFF) == 0);
    CHECK(mulaw_decode(0x80) == 32124);
    CHECK(mulaw_decode(0x00) == -32124);
}

// 되돌린 값의 오차가 μ-law 단계 폭의 절반 정도 안에 들어온다 (약 3%)
static void test_round_trip_error(void)
{
    for (int32_t s = -32768; s <= 32767; s += 7) {
        int16_t back = mulaw_decode(mulaw_encode((int16_t)s));
        int32_t err = abs(back - s);
        int32_t mag = abs(s) > 32124 ? 32124 : abs(s);
        CHECK(err <= mag / 32 + 8 || abs(s) > 32124);
        if (check_failures) {
            printf("  s=%d back=%d\n", (int)s, back);
            return;
        }
    }
}

// 부호가 유지되고, 크기 순서가 뒤집히지 않는다
static void test_monotonic(void)
{
    int16_t prev = mulaw_decode(mulaw_encode(-32768));
    for (int32_t s = -32768; s <= 32767; s += 13) {
        int16_t back = mulaw_decode(mulaw_encode((int16_t)s));
        CHECK(back >= prev);
        CHECK((s >= 0) == (back >= 0) || back == 0);
        prev = back;
        if (check_failures) return;
    }
}

int main(void)
{
    test_known_codes();
    test_round_trip_error();
    test_monotonic();
    CHECK_SUMMARY();
}
