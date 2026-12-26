/*
 * DualKey - lockout.h
 * Origin: own.
 * Purpose: edge filters for interrupt inputs: a time lock-out (first edge accepted at
 *          once, further edges within the window ignored) and the release-armed press
 *          filter used by the exit button.
 * Requirements: FR-11 / NFR-2 (exit button, 30 ms software lock-out, T-12).
 *
 * Wrap-safe: uses unsigned (now - last) arithmetic on the 32-bit ms time.
 */
#ifndef DUALKEY_LOCKOUT_H
#define DUALKEY_LOCKOUT_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t last_ms;
    bool     seen;
} lockout_t;

static inline bool lockout_accept(lockout_t *l, uint32_t now_ms, uint32_t window_ms)
{
    if (!l->seen || ((uint32_t)(now_ms - l->last_ms) >= window_ms)) {
        l->seen = true;
        l->last_ms = now_ms;
        return true;
    }
    return false;
}

/*
 * Press filter for an active-low button with a falling-edge interrupt (exit button):
 * the button is ARMED once the tick has seen the line high in `need` consecutive
 * samples (3 x 10 ms = 30 ms released). The first falling edge while armed is a press:
 * accepted at once (no added latency, NFR-2) and the filter disarms. Bounce at the
 * press and the whole release bounce happen while disarmed, so they are ignored.
 * (A plain "30 ms after the last accepted edge" lock-out let release bounce, 100 ms or
 * more after the press, through as a second press: seen in Wokwi, sim/scenarios.)
 * Concurrency: press_arm_tick() runs in the TIM3 ISR (prio 2) and must be called with
 * IRQs masked; press_arm_take() runs in the EXTI0 ISR (prio 1).
 */
typedef struct {
    volatile uint8_t high_ticks;
    volatile bool    armed;
} press_arm_t;

static inline void press_arm_tick(press_arm_t *a, bool line_high, uint8_t need)
{
    if (!line_high) {
        a->high_ticks = 0u;
        return;
    }
    if (a->high_ticks < need) {
        a->high_ticks = (uint8_t)(a->high_ticks + 1u);
    }
    if (a->high_ticks >= need) {
        a->armed = true;
    }
}

static inline bool press_arm_take(press_arm_t *a)
{
    if (!a->armed) {
        return false;
    }
    a->armed = false;
    a->high_ticks = 0u;
    return true;
}

#endif /* DUALKEY_LOCKOUT_H */
