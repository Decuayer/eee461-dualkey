/*
 * DualKey - keypad.h
 * Origin: own.
 * Purpose: 4x4 membrane keypad, matrix scan every TIM3 tick, posts EV_KEY.
 * Requirements: FR-2 (10 ms scan, 20 ms debounce), T-2, T-3, T-7, T-15.
 */
#ifndef DUALKEY_KEYPAD_H
#define DUALKEY_KEYPAD_H

#include "event_queue.h"

/* Rows PB12..15 open-drain released, cols PB8..11 pull-up. Call before the TIM3 tick. */
void keypad_init(event_queue_t *q);

/* TIM3 ISR context (every 10 ms): scan, debounce, push EV_KEY (arg = legend char). */
void keypad_scan_10ms(void);

#endif /* DUALKEY_KEYPAD_H */
