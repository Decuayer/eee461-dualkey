/*
 * DualKey - servo.c
 * Origin: own.
 * Purpose: SG90 bolt positions on top of bsp/pwm_tim1 (register-level TIM1).
 * Requirements: FR-4, NFR-1, NFR-7; T-15 probe (PB3 cleared at the CCR1 write).
 */
#include "servo.h"

#include "config.h"
#include "pwm_tim1.h"
#include "testpin.h"

void servo_init_locked(void)
{
    pwm_tim1_init(CFG_SERVO_LOCKED_US);
}

void servo_lock(void)
{
    pwm_tim1_set_us(CFG_SERVO_LOCKED_US);
}

void servo_unlock(void)
{
    pwm_tim1_set_us(CFG_SERVO_UNLOCKED_US);
    TP_T15_CLR();   /* '#' accepted -> CCR1 written (NFR-1 software part) */
}

bool servo_is_unlocked(void)
{
    return pwm_tim1_get_us() == CFG_SERVO_UNLOCKED_US;
}
