/*
 * DualKey - time_base.c
 * Origin: own.
 * Purpose: backend of port_time.h: milliseconds from the TIM4 32/64-bit time base
 *          (bsp/ts_tim4.c), so $EVT t_ms and SW timers share the latency clock.
 */
#include "port_time.h"
#include "ts_tim4.h"

uint32_t port_time_ms(void)
{
    return ts_now_ms();
}
