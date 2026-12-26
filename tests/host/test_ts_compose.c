/*
 * DualKey - test_ts_compose.c
 * Origin: own.
 * Purpose: host tests for bsp/ts_compose.h: the TIM4 64-bit time never goes
 *          backwards, whichever moment the overflow interrupt is serviced.
 * Requirements: NFR-1, NFR-2 (latency time stamps).
 */
#include <stdbool.h>
#include <stdint.h>

#include "check.h"
#include "ts_compose.h"

/* Model of the hardware: a true 64-bit time t (us). The counter is t & 0xFFFF.
 * The ISR has counted 'isr_count' overflows (it may lag the hardware by one).
 * UIF is pending while the ISR lags. Returns what ts_now_us64() would compute
 * if CNT is sampled at t_cnt and SR at t_sr (t_cnt <= t_sr). */
static uint64_t read_model(uint64_t t_cnt, uint64_t t_sr, uint32_t isr_count)
{
    const uint32_t hw_overflows_at_sr = (uint32_t)(t_sr >> 16);
    const bool uif = hw_overflows_at_sr > isr_count;
    return ts_compose(isr_count, (uint16_t)(t_cnt & 0xFFFFu), uif);
}

static void test_basic(void)
{
    CHECK(ts_compose(0u, 0u, false) == 0u);
    CHECK(ts_compose(0u, 0xFFFFu, false) == 0xFFFFu);
    CHECK(ts_compose(1u, 0u, false) == 0x10000u);
    CHECK(ts_compose(0u, 5u, true) == 0x10005u);        /* overflow not yet counted */
    CHECK(ts_compose(0u, 0xFFFEu, true) == 0xFFFEu);    /* CNT read just before wrap */
    CHECK(ts_compose(0xFFFFFFFFu, 0x1234u, false) == ((uint64_t)0xFFFFFFFFu << 16 | 0x1234u));
}

static void test_monotonic_around_overflow(void)
{
    /* Sweep every combination of read time around the wrap, with the ISR either
     * already done or still pending, and the SR read up to 20 us after CNT. */
    uint64_t prev = 0u;
    for (uint64_t base = 0xFF00u; base < 0x10100u; base++) {
        for (uint64_t gap = 0u; gap <= 20u; gap++) {
            const uint64_t t_cnt = base;
            const uint64_t t_sr = base + gap;
            /* ISR lags: it has only counted overflows up to t_cnt - 30 us */
            const uint32_t lagging = (uint32_t)((t_cnt >= 30u ? t_cnt - 30u : 0u) >> 16);
            const uint32_t prompt = (uint32_t)(t_cnt >> 16);
            const uint64_t a = read_model(t_cnt, t_sr, lagging);
            const uint64_t b = read_model(t_cnt, t_sr, prompt);
            CHECK(a == t_cnt);
            CHECK(b == t_cnt);
        }
        const uint64_t now = read_model(base, base, (uint32_t)((base - 10u) >> 16));
        CHECK(now >= prev);
        prev = now;
    }
}

static void test_ms_conversion(void)
{
    /* 49.7 days of ms fit in 32 bits; 2^32 us would wrap after 71 minutes */
    const uint64_t us = ts_compose(0x10000000u, 0u, false);   /* ~ 4.9 days */
    CHECK((uint32_t)(us / 1000u) == (uint32_t)(((uint64_t)0x10000000u << 16) / 1000u));
}

int main(void)
{
    RUN(test_basic);
    RUN(test_monotonic_around_overflow);
    RUN(test_ms_conversion);
    return CHECK_DONE();
}
