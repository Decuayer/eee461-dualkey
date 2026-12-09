/*
 * DualKey - clock.h
 * Origin: own.
 * Purpose: read back the configured clock tree from RCC registers and check the
 *          timer kernel clocks that TIM1..TIM4 prescalers depend on.
 */
#ifndef DUALKEY_BSP_CLOCK_H
#define DUALKEY_BSP_CLOCK_H

#include <stdbool.h>
#include <stdint.h>

uint32_t clock_hclk_hz(void);
uint32_t clock_tim_apb1_hz(void);   /* TIM2, TIM3, TIM4 kernel clock */
uint32_t clock_tim_apb2_hz(void);   /* TIM1 kernel clock             */

/* True if HCLK = 72 MHz and both timer clocks are 72 MHz (config.h). */
bool clock_verify(void);

#endif /* DUALKEY_BSP_CLOCK_H */
