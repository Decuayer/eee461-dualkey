/*
 * DualKey - test_lockout.c
 * Origin: own.
 * Purpose: host tests for app/lockout.h (exit-button 30 ms lock-out).
 * Requirements: FR-11, NFR-2, T-12.
 */
#include "check.h"
#include "config.h"
#include "lockout.h"

static void test_first_edge_immediate(void)
{
    lockout_t l = { 0u, false };
    CHECK(lockout_accept(&l, 0u, CFG_EXIT_LOCKOUT_MS));      /* even at t = 0 */
}

static void test_bounce_rejected(void)
{
    lockout_t l = { 0u, false };
    CHECK(lockout_accept(&l, 1000u, CFG_EXIT_LOCKOUT_MS));
    for (uint32_t t = 1001u; t < 1030u; t++) {
        CHECK(!lockout_accept(&l, t, CFG_EXIT_LOCKOUT_MS));
    }
    CHECK(lockout_accept(&l, 1030u, CFG_EXIT_LOCKOUT_MS));   /* window is 30 ms */
}

static void test_wraparound(void)
{
    lockout_t l = { 0u, false };
    CHECK(lockout_accept(&l, 0xFFFFFFF0u, CFG_EXIT_LOCKOUT_MS));
    CHECK(!lockout_accept(&l, 0x00000005u, CFG_EXIT_LOCKOUT_MS));  /* 21 ms later */
    CHECK(lockout_accept(&l, 0x0000000Eu, CFG_EXIT_LOCKOUT_MS));   /* 30 ms later */
}

/* Replays the Wokwi exit-button capture (sim/scenarios, PA0 VCD): press with 7 bounce
 * edges at 188.6..191.0 ms, release at 288.5 ms with ~70 bounce edges over 0.5 ms.
 * Ticks every 10 ms sample the line. Exactly one press must be accepted. */
static void test_press_arm_wokwi_trace(void)
{
    press_arm_t a = { 0u, false };
    unsigned presses = 0u;
    for (uint32_t t_us = 0u; t_us < 600000u; t_us += 10u) {
        bool high;
        if (t_us < 188579u) {
            high = true;
        } else if (t_us < 191007u) {
            high = ((t_us / 500u) % 2u) == 1u;            /* press bounce */
        } else if (t_us < 288500u) {
            high = false;                                 /* held */
        } else if (t_us < 289000u) {
            high = ((t_us / 20u) % 2u) == 0u;             /* release bounce */
        } else {
            high = true;
        }
        static bool prev = true;
        if (prev && !high) {                              /* falling edge -> EXTI0 */
            if (press_arm_take(&a)) {
                presses++;
            }
        }
        prev = high;
        if ((t_us % 10000u) == 0u) {
            press_arm_tick(&a, high, 3u);
        }
    }
    CHECK(presses == 1u);
}

static void test_press_arm_rules(void)
{
    press_arm_t a = { 0u, false };
    CHECK(!press_arm_take(&a));                       /* not armed at boot */
    press_arm_tick(&a, true, 3u);
    press_arm_tick(&a, true, 3u);
    CHECK(!press_arm_take(&a));                       /* 20 ms high: not yet */
    press_arm_tick(&a, true, 3u);
    CHECK(press_arm_take(&a));                        /* 30 ms high: press accepted */
    CHECK(!press_arm_take(&a));                       /* only once */
    press_arm_tick(&a, true, 3u);
    press_arm_tick(&a, false, 3u);                    /* a low sample restarts */
    press_arm_tick(&a, true, 3u);
    press_arm_tick(&a, true, 3u);
    CHECK(!press_arm_take(&a));
    press_arm_tick(&a, true, 3u);
    CHECK(press_arm_take(&a));
    for (int i = 0; i < 300; i++) {                   /* long idle: saturates, stays armed */
        press_arm_tick(&a, true, 3u);
    }
    CHECK(a.high_ticks == 3u && press_arm_take(&a));
}

int main(void)
{
    RUN(test_first_edge_immediate);
    RUN(test_bounce_rejected);
    RUN(test_wraparound);
    RUN(test_press_arm_wokwi_trace);
    RUN(test_press_arm_rules);
    return CHECK_DONE();
}
