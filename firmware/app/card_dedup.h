/*
 * DualKey - card_dedup.h
 * Origin: own.
 * Purpose: "the same UID within 2 s is ignored" (proposal 7.4), pure and host-tested.
 * Requirements: FR-1, FR-3.
 *
 * Sliding window: every read of the same UID restarts the window, so a card that is
 * read again and again while it rests on the reader is reported once. A different
 * UID is always accepted at once. Wrap-safe (unsigned difference).
 */
#ifndef DUALKEY_CARD_DEDUP_H
#define DUALKEY_CARD_DEDUP_H

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "iso14443a.h"

typedef struct {
    picc_uid_t last;
    uint32_t   t_ms;
    bool       valid;
} card_dedup_t;

static inline bool card_dedup_accept(card_dedup_t *d, const picc_uid_t *uid,
                                     uint32_t now_ms, uint32_t window_ms)
{
    const bool same = d->valid && (d->last.len == uid->len) &&
                      (memcmp(d->last.b, uid->b, uid->len) == 0);
    const bool recent = same && ((uint32_t)(now_ms - d->t_ms) < window_ms);
    d->last = *uid;
    d->t_ms = now_ms;
    d->valid = true;
    return !recent;
}

#endif /* DUALKEY_CARD_DEDUP_H */
