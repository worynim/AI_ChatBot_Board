#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "effects.h"

#define LEN 3000
#define OUT_MAX (LEN * 2 + EFFECT_ECHO_TAIL)

static int16_t src_buf[LEN];
static int16_t out[OUT_MAX];
static int16_t out2[OUT_MAX];
static effect_state_t st;
static size_t min_pos, max_pos;

static int16_t source(void *ctx, size_t i)
{
    (void)ctx;
    return src_buf[i];
}

// chunk씩 끝날 때까지 만든다. 커서 위치의 최소/최대도 기록한다
static size_t render_all(effect_t e, size_t start, size_t end, size_t chunk, int16_t *dst)
{
    effect_start(&st, e, start, end);
    min_pos = max_pos = effect_source_pos(&st);
    size_t total = 0, got;
    while ((got = effect_render(&st, source, NULL, dst + total, chunk)) > 0) {
        total += got;
        size_t p = effect_source_pos(&st);
        if (p < min_pos) min_pos = p;
        if (p > max_pos) max_pos = p;
        if (got < chunk) break;
    }
    CHECK(effect_render(&st, source, NULL, dst + total, chunk) == 0);  // 끝난 뒤에는 0
    return total;
}

static void fill_ramp(void)
{
    for (int i = 0; i < LEN; i++) {
        src_buf[i] = (int16_t)(i * 7 - 10000);
    }
}

static void test_names(void)
{
    CHECK(strcmp(effect_name(EFFECT_NORMAL), "NORMAL") == 0);
    CHECK(strcmp(effect_name(EFFECT_CHIPMUNK), "CHIPMUNK") == 0);
    CHECK(strcmp(effect_name(EFFECT_ECHO), "ECHO") == 0);
    CHECK(strcmp(effect_name(EFFECT_8BIT), "8BIT") == 0);
    CHECK(strcmp(effect_name(EFFECT_CHORUS), "CHORUS") == 0);
}

static void test_normal_identity(void)
{
    fill_ramp();
    size_t n = render_all(EFFECT_NORMAL, 100, 2000, 320, out);
    CHECK(n == 1900);
    CHECK(memcmp(out, src_buf + 100, n * sizeof(int16_t)) == 0);
}

static void test_reverse(void)
{
    fill_ramp();
    size_t n = render_all(EFFECT_REVERSE, 100, 2000, 320, out);
    CHECK(n == 1900);
    for (size_t i = 0; i < n; i++) {
        CHECK(out[i] == src_buf[1999 - i]);
    }
}

static void test_resample_lengths(void)
{
    fill_ramp();
    size_t n = render_all(EFFECT_CHIPMUNK, 0, LEN, 320, out);
    CHECK(labs((long)n - (long)(LEN / 1.6)) <= 2);
    n = render_all(EFFECT_MONSTER, 0, LEN, 320, out);
    CHECK(labs((long)n - (long)(LEN / 0.7)) <= 2);
    // 램프를 보간하면 값이 계속 커진다
    for (size_t i = 1; i < n; i++) {
        CHECK(out[i] >= out[i - 1]);
    }
}

static void test_robot(void)
{
    // 800Hz 사인: 길이는 그대로, 출력은 0이 아니고 범위 안
    for (int i = 0; i < LEN; i++) {
        src_buf[i] = (int16_t)(20000 * sin(2 * M_PI * 800 * i / 16000));
    }
    size_t n = render_all(EFFECT_ROBOT, 0, LEN, 320, out);
    CHECK(n == LEN);
    int peak = 0;
    for (size_t i = 0; i < n; i++) {
        if (abs(out[i]) > peak) peak = abs(out[i]);
    }
    CHECK(peak > 1000);

    // 무음이면 반송파가 있어도 조용하다
    memset(src_buf, 0, sizeof(src_buf));
    render_all(EFFECT_ROBOT, 0, LEN, 320, out);
    peak = 0;
    for (size_t i = 0; i < LEN; i++) {
        if (abs(out[i]) > peak) peak = abs(out[i]);
    }
    CHECK(peak == 0);
}

static void test_echo(void)
{
    memset(src_buf, 0, sizeof(src_buf));
    src_buf[0] = 20000;
    size_t n = render_all(EFFECT_ECHO, 0, LEN, 320, out);
    CHECK(n == LEN + EFFECT_ECHO_TAIL);
    CHECK(out[0] == 20000);
    CHECK(out[1] == 0);
    CHECK(out[EFFECT_ECHO_DELAY] == 10000);
    CHECK(out[EFFECT_ECHO_DELAY * 2] == 5000);
    CHECK(out[EFFECT_ECHO_DELAY * 2 + 1] == 0);
}

static void test_8bit(void)
{
    fill_ramp();
    size_t n = render_all(EFFECT_8BIT, 100, 2000, 320, out);
    CHECK(n == 1900);
    for (size_t i = 0; i < n; i++) {
        CHECK(out[i] % 2048 == 0);            // 위 5비트만 남는다
        CHECK(out[i] == out[i - i % 4]);      // 4샘플씩 같은 값
    }
    CHECK(out[0] != out[n - 1]);
}

static void test_alien_chorus_lengths(void)
{
    fill_ramp();
    CHECK(render_all(EFFECT_ALIEN, 100, 2000, 320, out) == 1900);
    CHECK(render_all(EFFECT_CHORUS, 100, 2000, 320, out) == 1900 + EFFECT_CHORUS_TAIL);

    // 충격 하나 → 원음(0), 20ms±3ms, 30ms±3ms 근처에 늦은 목소리가 나온다
    memset(src_buf, 0, sizeof(src_buf));
    src_buf[0] = 20000;
    size_t n = render_all(EFFECT_CHORUS, 0, LEN, 320, out);
    CHECK(out[0] != 0);
    int near1 = 0, near2 = 0, other = 0;
    for (size_t i = 1; i < n; i++) {
        if (out[i] == 0) continue;
        if (i >= 320 - 50 && i <= 320 + 50) near1++;
        else if (i >= 480 - 50 && i <= 480 + 50) near2++;
        else other++;
    }
    CHECK(near1 > 0 && near2 > 0 && other == 0);
}

static void test_cursor_in_range(void)
{
    fill_ramp();
    for (effect_t e = 0; e < EFFECT_COUNT; e++) {
        render_all(e, 100, 2000, 320, out);
        CHECK(min_pos >= 100 && max_pos <= 2000);
    }
}

static void test_chunk_independent(void)
{
    fill_ramp();
    for (effect_t e = 0; e < EFFECT_COUNT; e++) {
        size_t a = render_all(e, 50, LEN, 7, out);
        size_t b = render_all(e, 50, LEN, OUT_MAX, out2);
        CHECK(a == b);
        CHECK(memcmp(out, out2, a * sizeof(int16_t)) == 0);
    }
}

int main(void)
{
    test_names();
    test_normal_identity();
    test_reverse();
    test_resample_lengths();
    test_robot();
    test_echo();
    test_8bit();
    test_alien_chorus_lengths();
    test_cursor_in_range();
    test_chunk_independent();
    CHECK_SUMMARY();
}
