/*
 * DualKey - ts_compose.h
 * Origin: own.
 * Purpose: pure helper that turns (software overflow count, 16-bit TIM4 counter,
 *          pending update flag) into a monotonic 64-bit microsecond time.
 *          No hardware access, so it is unit-tested on the PC (tests/host).
 * Requirements: NFR-1, NFR-2, T-1, T-12, T-15 (latency time stamps never go backwards).
 *
 * The race: TIM4 overflows (CNT 0xFFFF -> 0) and sets SR.UIF; the ISR that
 * increments the overflow count may not have run yet when we read. The caller
 * reads, with interrupts disabled, in this order: hi = overflow count, lo = CNT,
 * then uif = SR.UIF.
 *  - UIF set and lo small (< 0x8000): the overflow happened before CNT was read,
 *    so the overflow is not yet counted in hi -> use hi + 1.
 *  - UIF set and lo large: CNT was read just before the overflow (UIF became set
 *    between the CNT and SR reads) -> hi is still right.
 * The half-range split is safe because the reads take < 32 ms (32768 us).
 */
#ifndef DUALKEY_TS_COMPOSE_H
#define DUALKEY_TS_COMPOSE_H

#include <stdbool.h>
#include <stdint.h>

static inline uint64_t ts_compose(uint32_t overflows, uint16_t cnt, bool uif_pending)
{
    uint64_t hi = overflows;
    if (uif_pending && (cnt < 0x8000u)) {
        hi += 1u;
    }
    return (hi << 16) | (uint64_t)cnt;
}

#endif /* DUALKEY_TS_COMPOSE_H */
