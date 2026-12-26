/*
 * DualKey - exti.h
 * Origin: own.
 * Purpose: EXTI0 exit button (PA0, falling edge) and EXTI1 door reed switch
 *          (PA1, both edges); ISRs only push events into the queue.
 * Requirements: FR-11, NFR-2, FR-4 (door closed -> relock), FR-12, T-12, T-13.
 */
#ifndef DUALKEY_EXTI_H
#define DUALKEY_EXTI_H

#include <stdbool.h>

#include "event_queue.h"

void exti_init(event_queue_t *q);
bool exti_door_is_open(void);     /* current reed level (true = open) */

/* TIM3 tick (10 ms): arms the exit button after 30 ms released (app/lockout.h). */
void exti_tick_10ms(void);

#endif /* DUALKEY_EXTI_H */
