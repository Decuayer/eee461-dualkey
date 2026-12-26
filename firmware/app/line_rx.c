/*
 * DualKey - line_rx.c
 * Origin: own.
 * Purpose: UART command line assembly, see line_rx.h.
 * Requirements: FR-9.
 */
#include "line_rx.h"

#include <string.h>

void lrx_init(line_rx_t *l)
{
    memset(l, 0, sizeof *l);
}

bool lrx_feed(line_rx_t *l, uint8_t byte)
{
    if (byte == (uint8_t)'$') {                 /* (re)start: a new '$' wins */
        memset(l->acc, 0, l->acc_len);          /* an aborted line may hold a PIN */
        l->in_line = true;
        l->acc_overflow = false;
        l->acc[0] = '$';
        l->acc_len = 1u;
        return false;
    }
    if (!l->in_line) {
        return false;
    }
    if ((byte == (uint8_t)'\r') || (byte == (uint8_t)'\n')) {
        const uint32_t n = l->acc_len;
        l->in_line = false;
        l->acc_len = 0u;
        if (l->ready_full) {
            memset(l->acc, 0, n);
            l->dropped = l->dropped + 1u;
            return false;
        }
        memcpy(l->ready, l->acc, n);
        memset(l->acc, 0, n);                   /* NFR-8: no PIN left behind */
        l->ready[n] = '\0';
        l->ready_len = n;
        l->ready_too_long = l->acc_overflow;
        l->ready_full = true;                   /* publish last */
        return true;
    }
    if (l->acc_len < (PROTO_MAX_LINE - 1u)) {
        l->acc[l->acc_len++] = (char)byte;
    } else {
        l->acc_overflow = true;
    }
    return false;
}

bool lrx_take(line_rx_t *l, char *out, size_t cap, size_t *len, bool *too_long)
{
    if (!l->ready_full || (cap == 0u)) {
        return false;
    }
    size_t n = l->ready_len;
    if (n >= cap) {
        n = cap - 1u;
    }
    memcpy(out, l->ready, n);
    out[n] = '\0';
    memset(l->ready, 0, sizeof l->ready);       /* NFR-8: $CMD,ADD carries a PIN */
    *len = n;
    *too_long = l->ready_too_long;
    l->ready_full = false;                      /* slot free for the ISR */
    return true;
}
