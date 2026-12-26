/*
 * DualKey - usart1_io.h
 * Origin: own.
 * Purpose: USART1 data path: TX queue drained by DMA1 Ch4 (hardware) or the TXE
 *          interrupt (SIM_BUILD), RX by the RXNE interrupt into a line buffer.
 * Requirements: FR-9, FR-10, T-11, T-23.
 */
#ifndef DUALKEY_USART1_IO_H
#define DUALKEY_USART1_IO_H

#include "event_queue.h"

/* After usart1_init() (HAL sets baud rate, UE/TE/RE). Posts EV_UART_LINE to q. */
void usart1_io_init(event_queue_t *q);

/* DMA transfer errors since boot (DMA1 TEIF4), for diagnostics. */
uint32_t usart1_io_tx_errors(void);

#endif /* DUALKEY_USART1_IO_H */
