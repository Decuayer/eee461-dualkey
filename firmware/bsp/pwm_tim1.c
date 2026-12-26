/*
 * DualKey - pwm_tim1.c
 * Origin: own (register-level, CMSIS stm32f103xb.h; no HAL_TIM_*).
 * Purpose: servo PWM: TIM1 PSC 71 -> 1 MHz, ARR 19999 -> 50 Hz, CCR1 = pulse in us.
 * Requirements: FR-4, NFR-1, NFR-7.
 *
 * RM0008 14 (advanced-control timer TIM1):
 *  - 14.4.18 TIMx_BDTR.MOE must be 1, otherwise OC1 stays in its idle state even
 *    with CC1E = 1 (the general-purpose timers have no such bit).
 *  - CCMR1.OC1M = 110 (PWM mode 1: high while CNT < CCR1) with OC1PE (preload) and
 *    CR1.ARPE, so a new CCR1 is applied only at an update event: no runt pulses.
 *  - EGR.UG once to copy PSC/ARR/CCR1 from the preload registers (URS = 1 so this
 *    does not set UIF).
 * Polarity stays non-inverted (CC1P = 0): PA8 is AF open-drain with an external
 * 4.7 k pull-up to 5 V (proposal 6.4). Output "high" releases the line, the pull-up
 * makes it 5 V; "low" pulls it to 0 V. So the 5 V pulse width equals CCR1 us.
 * Wokwi has no pull-up resistor model on PA8, so SIM_BUILD uses AF push-pull
 * (3.3 V pulses): same timer code, only the pin mode nibble differs.
 * PA8 is connected only at an update event (start of a period), so the first pulse
 * the servo sees is a complete LOCKED pulse (NFR-7: never a short "runt" pulse).
 */
#include "pwm_tim1.h"

#include "config.h"
#include "gpio.h"
#include "stm32f1xx.h"

#ifdef SIM_BUILD
#define SERVO_PIN_CFG GPIO_CFG_AF_PP_2MHZ
#else
#define SERVO_PIN_CFG GPIO_CFG_AF_OD_2MHZ   /* CNF = 11, MODE = 10 */
#endif

/* > 25 ms worth of polling at 72 MHz even at 1 cycle per iteration. */
#define UPDATE_WAIT_LOOPS 2000000u

void pwm_tim1_init(uint16_t pulse_us)
{
    RCC->APB2ENR |= RCC_APB2ENR_TIM1EN | RCC_APB2ENR_IOPAEN;
    (void)RCC->APB2ENR;

    TIM1->CR1 = TIM_CR1_URS;
    TIM1->PSC = CFG_TIM1_PSC;
    TIM1->ARR = CFG_TIM1_ARR;
    TIM1->CCR1 = pulse_us;
    TIM1->CCMR1 = (6uL << TIM_CCMR1_OC1M_Pos) | TIM_CCMR1_OC1PE;  /* PWM1, preload */
    TIM1->CCER = TIM_CCER_CC1E;                                    /* CC1P = 0 */
    TIM1->BDTR = TIM_BDTR_MOE;
    TIM1->EGR = TIM_EGR_UG;
    TIM1->SR = 0u;
    TIM1->CR1 = TIM_CR1_URS | TIM_CR1_ARPE | TIM_CR1_CEN;

    /* Wait for the first counter overflow, then hand PA8 to TIM1 right at the
     * start of a period. Until then PA8 is a floating input (reset state) and
     * the external pull-up holds the servo line high: no pulses, servo ignores it. */
    for (uint32_t i = 0u; (i < UPDATE_WAIT_LOOPS) && ((TIM1->SR & TIM_SR_UIF) == 0u); i++) {
    }
    TIM1->SR = ~TIM_SR_UIF;
    gpio_pin_cfg(GPIOA, 8u, SERVO_PIN_CFG);
}

void pwm_tim1_set_us(uint16_t pulse_us)
{
    TIM1->CCR1 = pulse_us;
}

uint16_t pwm_tim1_get_us(void)
{
    return (uint16_t)TIM1->CCR1;
}
