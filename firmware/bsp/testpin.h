/*
 * DualKey - testpin.h
 * Origin: own (register-level, BSRR writes only).
 * Purpose: PB3 timing test pin for the logic analyzer. One pin, three uses, chosen
 *          at build time with -DDUALKEY_TESTPIN=T3|T7|T15|NONE (CMake option):
 *            T3  : toggled in every TIM3 tick ISR        -> 10.0 ms +-1 % (FR-2, T-3)
 *            T7  : set at the event, cleared after last OLED byte (FR-6, T-7)
 *            T15 : set when '#' is accepted, cleared at the CCR1 write (NFR-1, T-15)
 *            T23 : high while a UART frame is moved by DMA1 Ch4 (start -> TC IRQ), T-23
 *          Unused probes compile to nothing, so they cost no time in other builds.
 */
#ifndef DUALKEY_BSP_TESTPIN_H
#define DUALKEY_BSP_TESTPIN_H

#include "stm32f1xx.h"

#define TP_SET()    (GPIOB->BSRR = GPIO_BSRR_BS3)
#define TP_CLR()    (GPIOB->BSRR = GPIO_BSRR_BR3)
#define TP_TOGGLE() (GPIOB->BSRR = ((GPIOB->ODR & GPIO_ODR_ODR3) != 0u) ? GPIO_BSRR_BR3 \
                                                                         : GPIO_BSRR_BS3)

#define TESTPIN_NONE 0
#define TESTPIN_T3   3
#define TESTPIN_T7   7
#define TESTPIN_T15  15
#define TESTPIN_T23  23

#ifndef DUALKEY_TESTPIN
#define DUALKEY_TESTPIN TESTPIN_T3
#endif

#if DUALKEY_TESTPIN == TESTPIN_T3
#define TP_T3_TOGGLE() TP_TOGGLE()
#else
#define TP_T3_TOGGLE() ((void)0)
#endif

#if DUALKEY_TESTPIN == TESTPIN_T7
#define TP_T7_SET() TP_SET()
#define TP_T7_CLR() TP_CLR()
#else
#define TP_T7_SET() ((void)0)
#define TP_T7_CLR() ((void)0)
#endif

#if DUALKEY_TESTPIN == TESTPIN_T15
#define TP_T15_SET() TP_SET()
#define TP_T15_CLR() TP_CLR()
#else
#define TP_T15_SET() ((void)0)
#define TP_T15_CLR() ((void)0)
#endif

#if DUALKEY_TESTPIN == TESTPIN_T23
#define TP_T23_SET() TP_SET()
#define TP_T23_CLR() TP_CLR()
#else
#define TP_T23_SET() ((void)0)
#define TP_T23_CLR() ((void)0)
#endif

/* PB3 push-pull 2 MHz, low. Call after afio_init() (PB3 is JTDO after reset). */
void testpin_init(void);

#endif /* DUALKEY_BSP_TESTPIN_H */
