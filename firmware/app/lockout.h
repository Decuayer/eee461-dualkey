/*
 * DualKey - lockout.h
 * Origin: own.
 * Purpose: edge lock-out filter for interrupt inputs: the first edge is accepted at
 *          once (lowest latency), further edges within the window are ignored.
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

#endif /* DUALKEY_LOCKOUT_H */
