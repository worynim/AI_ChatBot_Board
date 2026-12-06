#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef enum { DEBOUNCE_NONE, DEBOUNCE_PRESSED, DEBOUNCE_RELEASED } debounce_event_t;

typedef struct {
    bool stable;    // 확정된 상태 (false: 안 눌림)
    uint8_t count;  // stable과 다른 값이 연속으로 들어온 횟수
} debounce_t;

// 같은 값이 3회 연속이면 상태를 바꾸고 이벤트를 반환한다
debounce_event_t debounce_update(debounce_t *d, bool raw_pressed);
