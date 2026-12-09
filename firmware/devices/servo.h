/*
 * DualKey - servo.h
 * Origin: own.
 * Purpose: bolt control (lock_ctrl): LOCKED 600 us / UNLOCKED 1500 us.
 * Requirements: FR-4, FR-11, NFR-1, NFR-2, NFR-7, T-5, T-12, T-15, T-20.
 */
#ifndef DUALKEY_SERVO_H
#define DUALKEY_SERVO_H

#include <stdbool.h>

/* First peripheral action after the clock tree (NFR-7). */
void servo_init_locked(void);
void servo_lock(void);
void servo_unlock(void);
bool servo_is_unlocked(void);

#endif /* DUALKEY_SERVO_H */
