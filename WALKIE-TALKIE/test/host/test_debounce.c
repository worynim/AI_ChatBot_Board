#include "check.h"
#include "debounce.h"

static void test_press_after_three(void)
{
    debounce_t d = {0};
    CHECK(debounce_update(&d, true) == DEBOUNCE_NONE);
    CHECK(debounce_update(&d, true) == DEBOUNCE_NONE);
    CHECK(debounce_update(&d, true) == DEBOUNCE_PRESSED);
    CHECK(debounce_update(&d, true) == DEBOUNCE_NONE);
}

static void test_glitch_ignored(void)
{
    debounce_t d = {0};
    const bool seq[] = {true, true, false, true, true};
    for (unsigned i = 0; i < sizeof(seq) / sizeof(seq[0]); i++) {
        CHECK(debounce_update(&d, seq[i]) == DEBOUNCE_NONE);
    }
}

static void test_release(void)
{
    debounce_t d = {.stable = true};
    CHECK(debounce_update(&d, false) == DEBOUNCE_NONE);
    CHECK(debounce_update(&d, false) == DEBOUNCE_NONE);
    CHECK(debounce_update(&d, false) == DEBOUNCE_RELEASED);
}

int main(void)
{
    test_press_after_three();
    test_glitch_ignored();
    test_release();
    CHECK_SUMMARY();
}
