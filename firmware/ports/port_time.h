/*
 * DualKey - port_time.h
 * Origin: own.
 * Purpose: monotonic millisecond time for app/ (t_ms in $EVT frames, SW timers).
 *          Step A: HAL SysTick count. Step B: derived from the TIM4 32-bit time.
 */
#ifndef DUALKEY_PORT_TIME_H
#define DUALKEY_PORT_TIME_H

#include <stdint.h>

uint32_t port_time_ms(void);

#endif /* DUALKEY_PORT_TIME_H */
