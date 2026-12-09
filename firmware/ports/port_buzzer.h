/*
 * DualKey - port_buzzer.h
 * Origin: own.
 * Purpose: tone output used by devices/buzzer.c (target: bsp/pwm_tim2.c, host: fake).
 * Requirements: FR-7, FR-12.
 */
#ifndef DUALKEY_PORT_BUZZER_H
#define DUALKEY_PORT_BUZZER_H

#include <stdint.h>

/* Start a square wave with TIM2 ARR = arr (1 MHz / (arr + 1)), 50 % duty,
 * effective immediately; arr = 0 silences the buzzer. */
void port_buzzer_tone(uint16_t arr);

#endif /* DUALKEY_PORT_BUZZER_H */
