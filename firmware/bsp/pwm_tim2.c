/*
 * DualKey - pwm_tim2.c
 * Origin: own (register-level, CMSIS stm32f103xb.h; no HAL_TIM_*).
 * Purpose: TIM2 PSC 71 -> 1 MHz; ARR 499/999/249 -> 2/1/4 kHz; CCR3 = (ARR+1)/2.
 * Requirements: FR-7 (2 kHz / 1 kHz +-2 %), FR-12 (4 kHz), T-8.
 *
 * RM0008 15.4: CCMR2.OC3M = 110 (PWM mode 1) + OC3PE, CR1.ARPE. A tone change
 * writes ARR/CCR3 and then EGR.UG: the counter restarts and the preload values are
 * loaded at once (URS = 1, no interrupt), so tone start/stop is aligned to the
 * TIM3 tick that requested it (burst length exact to the tick, T-8 +-5 ms).
 * Silence = CCR3 0 -> PA2 stays low.
 */
#include "pwm_tim2.h"

#include "config.h"
#include "gpio.h"
#include "port_buzzer.h"
#include "stm32f1xx.h"

void pwm_tim2_init(void)
{
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN;
    (void)RCC->APB1ENR;

    TIM2->CR1 = TIM_CR1_URS;
    TIM2->PSC = CFG_TIM2_PSC;
    TIM2->ARR = CFG_BUZ_ARR_1KHZ;
    TIM2->CCR3 = 0u;
    TIM2->CCMR2 = (6uL << TIM_CCMR2_OC3M_Pos) | TIM_CCMR2_OC3PE;
    TIM2->CCER = TIM_CCER_CC3E;
    TIM2->EGR = TIM_EGR_UG;
    TIM2->SR = 0u;
    TIM2->CR1 = TIM_CR1_URS | TIM_CR1_ARPE | TIM_CR1_CEN;

    gpio_pin_cfg(GPIOA, 2u, GPIO_CFG_AF_PP_2MHZ);
}

void port_buzzer_tone(uint16_t arr)
{
    if (arr == 0u) {
        TIM2->CCR3 = 0u;
    } else {
        TIM2->ARR = arr;
        TIM2->CCR3 = ((uint32_t)arr + 1u) / 2u;
    }
    TIM2->EGR = TIM_EGR_UG;
}
