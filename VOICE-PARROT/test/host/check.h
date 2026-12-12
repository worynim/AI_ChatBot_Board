#pragma once

#include <stdio.h>

static int check_failures;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);           \
            check_failures++;                                                \
        }                                                                    \
    } while (0)

#define CHECK_SUMMARY()                                                      \
    do {                                                                     \
        printf("%s: %s\n", __FILE__, check_failures ? "FAILED" : "PASS");    \
        return check_failures ? 1 : 0;                                       \
    } while (0)
