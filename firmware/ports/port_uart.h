/*
 * DualKey - port_uart.h
 * Origin: own.
 * Purpose: PC-link output interface for app/ (target: Core/Src/usart1.c).
 *          Step A: blocking. Step D/E: DMA1 Ch4 on hardware, TXE IRQ in SIM_BUILD.
 * Requirements: FR-10.
 */
#ifndef DUALKEY_PORT_UART_H
#define DUALKEY_PORT_UART_H

#include <stddef.h>

void port_uart_write(const char *data, size_t len);

#endif /* DUALKEY_PORT_UART_H */
