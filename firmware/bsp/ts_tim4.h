/*
 * DualKey - ts_tim4.h
 * Origin: own.
 * Purpose: TIM4 free-running 1 MHz time base: 64-bit microseconds (48 bits used),
 *          32-bit milliseconds for $EVT t_ms and software timers.
 * Requirements: NFR-1, NFR-2 (latency measurement), FR-10 (t_ms), T-1, T-12, T-15.
 */
#ifndef DUALKEY_TS_TIM4_H
#define DUALKEY_TS_TIM4_H

#include <stdint.h>

void     ts_tim4_init(void);
uint64_t ts_now_us64(void);       /* safe from thread and ISR context */
uint32_t ts_now_us(void);         /* low 32 bits, for short deltas (wraps every 71 min) */
uint32_t ts_now_ms(void);         /* wraps after 49.7 days */
void     ts_delay_us(uint32_t us);/* busy wait, init-time only */

#endif /* DUALKEY_TS_TIM4_H */
