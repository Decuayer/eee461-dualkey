/*
 * DualKey - port_uart.h
 * Origin: own.
 * Purpose: PC-link interface for app/ (target: bsp/usart1_io.c, DMA1 Ch4 TX on
 *          hardware, TXE interrupt in SIM_BUILD; host: tests/host/fakes/fake_uart.c).
 * Requirements: FR-9, FR-10, T-11, T-23.
 */
#ifndef DUALKEY_PORT_UART_H
#define DUALKEY_PORT_UART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Queue one line (1..127 bytes, incl. CR LF) for transmission and start the
 * transfer if the link is idle. Never blocks. False if the 16-frame queue is full
 * (the frame is lost and counted) or the line is too long. */
bool port_uart_write(const char *data, size_t len);

/* Frames lost because the TX queue was full, since boot. */
uint32_t port_uart_tx_dropped(void);
/* Free frame slots in the TX queue. */
uint32_t port_uart_tx_free(void);

/* Take a received command line (starts with '$', no CR/LF) if one is ready.
 * *too_long = the line was longer than the buffer (reply NAK,TOO_LONG). */
bool port_uart_take_line(char *out, size_t cap, size_t *len, bool *too_long);

#endif /* DUALKEY_PORT_UART_H */
