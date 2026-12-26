/*
 * DualKey - line_rx.h
 * Origin: own.
 * Purpose: assemble received UART bytes into command lines (USART1 RXNE ISR feeds
 *          bytes, main loop takes complete lines). Pure C, host-tested.
 * Requirements: FR-9 (UART admin commands), proposal 7.5 (NAK TOO_LONG / SYNTAX).
 *
 * A line starts at '$' (bytes before it are ignored, so a stray CR/LF or noise
 * cannot form a command) and ends at CR or LF. If it grows beyond the buffer, the
 * rest up to the line end is discarded and the line is delivered as "too long" so the
 * main loop can reply NAK,TOO_LONG. One finished line is held until the main loop
 * takes it; a line that completes while the previous one is still waiting is dropped
 * and counted (the PC waits for the reply before sending the next command).
 */
#ifndef DUALKEY_LINE_RX_H
#define DUALKEY_LINE_RX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "protocol.h"

typedef struct {
    char              acc[PROTO_MAX_LINE];   /* being received (ISR only)     */
    uint32_t          acc_len;
    bool              in_line;
    bool              acc_overflow;
    char              ready[PROTO_MAX_LINE]; /* finished line, NUL-terminated */
    uint32_t          ready_len;
    volatile bool     ready_full;            /* set by ISR, cleared by main   */
    bool              ready_too_long;
    volatile uint32_t dropped;
} line_rx_t;

void lrx_init(line_rx_t *l);
/* ISR: one received byte. Returns true when a line has just become ready. */
bool lrx_feed(line_rx_t *l, uint8_t byte);
/* Main: copy the ready line (without CR/LF) into out, free the slot.
 * Returns false if none is ready. *too_long tells the line was cut. */
bool lrx_take(line_rx_t *l, char *out, size_t cap, size_t *len, bool *too_long);

#endif /* DUALKEY_LINE_RX_H */
