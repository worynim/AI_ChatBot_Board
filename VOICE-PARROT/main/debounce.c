#include "debounce.h"

#define DEBOUNCE_SAMPLES 3

debounce_event_t debounce_update(debounce_t *d, bool raw_pressed)
{
    if (raw_pressed == d->stable) {
        d->count = 0;
        return DEBOUNCE_NONE;
    }
    if (++d->count < DEBOUNCE_SAMPLES) {
        return DEBOUNCE_NONE;
    }
    d->stable = raw_pressed;
    d->count = 0;
    return raw_pressed ? DEBOUNCE_PRESSED : DEBOUNCE_RELEASED;
}
