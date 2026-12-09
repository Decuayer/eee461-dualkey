/*
 * DualKey - pwm_tim1.h
 * Origin: own.
 * Purpose: TIM1_CH1 50 Hz servo PWM on PA8, pulse width in microseconds.
 * Requirements: FR-4 (1500/600 us +-10 us), NFR-1, NFR-7, T-5, T-20.
 */
#ifndef DUALKEY_PWM_TIM1_H
#define DUALKEY_PWM_TIM1_H

#include <stdint.h>

/* Start the PWM with the given pulse already loaded, then connect PA8. */
void pwm_tim1_init(uint16_t pulse_us);

/* New pulse width; takes effect at the next 20 ms period (CCR1 preload). */
void pwm_tim1_set_us(uint16_t pulse_us);

uint16_t pwm_tim1_get_us(void);

#endif /* DUALKEY_PWM_TIM1_H */
