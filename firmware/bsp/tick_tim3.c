/*
 * DualKey - tick_tim3.c
 * Origin: own (register-level, CMSIS stm32f103xb.h; no HAL_TIM_*).
 * Purpose: TIM3 update interrupt at 100 Hz, NVIC priority 2.
 * Requirements: FR-2, T-3 (PB3 toggles here in the T3 test-pin build -> 50 Hz square
 *               wave, each level 10.0 ms).
 *
 * RM0008 15.4: kernel clock 72 MHz (2 x PCLK1, clock_verify()), PSC 7199 -> 10 kHz,
 * ARR 99 -> 100 Hz (static asserts in config.h). The update flag is cleared first in
 * the ISR so the late write cannot re-trigger the interrupt (Cortex-M3 write buffer).
 */
#include "tick_tim3.h"

#include "config.h"
#include "stm32f1xx.h"
#include "testpin.h"

#define TIM3_NVIC_PRIO 2u

static volatile uint32_t s_ticks;
static tick_hook_t s_hook;

void tick_tim3_init(tick_hook_t hook)
{
    s_hook = hook;
    RCC->APB1ENR |= RCC_APB1ENR_TIM3EN;
    (void)RCC->APB1ENR;

    TIM3->CR1 = TIM_CR1_URS;
    TIM3->PSC = CFG_TIM3_PSC;
    TIM3->ARR = CFG_TIM3_ARR;
    TIM3->CNT = 0u;
    TIM3->EGR = TIM_EGR_UG;
    TIM3->SR = 0u;
    TIM3->DIER = TIM_DIER_UIE;

    NVIC_SetPriority(TIM3_IRQn, TIM3_NVIC_PRIO);
    NVIC_ClearPendingIRQ(TIM3_IRQn);
    NVIC_EnableIRQ(TIM3_IRQn);
    TIM3->CR1 = TIM_CR1_URS | TIM_CR1_ARPE | TIM_CR1_CEN;
}

void TIM3_IRQHandler(void)
{
    if ((TIM3->SR & TIM_SR_UIF) != 0u) {
        TIM3->SR = ~TIM_SR_UIF;
        TP_T3_TOGGLE();
        s_ticks = s_ticks + 1u;
        if (s_hook != 0) {
            s_hook();
        }
    }
}

uint32_t tick_count(void)
{
    return s_ticks;
}
