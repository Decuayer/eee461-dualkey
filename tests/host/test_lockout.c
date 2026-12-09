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

int main(void)
{
    RUN(test_first_edge_immediate);
    RUN(test_bounce_rejected);
    RUN(test_wraparound);
    return CHECK_DONE();
}
