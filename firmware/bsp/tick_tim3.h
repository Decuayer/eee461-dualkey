/*
 * DualKey - tick_tim3.h
 * Origin: own.
 * Purpose: TIM3 100 Hz system tick (keypad scan, buzzer patterns, software timers).
 * Requirements: FR-2 (scan period 10 ms +-1 %), T-3.
 */
#ifndef DUALKEY_TICK_TIM3_H
#define DUALKEY_TICK_TIM3_H

#include <stdint.h>

typedef void (*tick_hook_t)(void);

/* hook runs in the TIM3 ISR (NVIC prio 2) every 10 ms; keep it short (< 50 us). */
void     tick_tim3_init(tick_hook_t hook);
uint32_t tick_count(void);   /* 10 ms ticks since init */

#endif /* DUALKEY_TICK_TIM3_H */
