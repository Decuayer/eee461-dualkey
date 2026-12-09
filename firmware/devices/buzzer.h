/*
 * DualKey - buzzer.h
 * Origin: own.
 * Purpose: buzzer pattern sequencer, advanced by the 10 ms TIM3 tick.
 * Requirements: FR-7 (key 2 kHz 100 ms, deny 1 kHz 1 s), FR-12 (alarm 4 kHz), T-8, T-13.
 *
 * Concurrency: buzzer_play()/buzzer_stop() only post a request (one byte); the tick
 * (TIM3 ISR) owns all sequencer state and the timer, so no critical section is needed.
 * A request starts at the next tick, so every tone lasts exactly N x 10 ms.
 */
#ifndef DUALKEY_BUZZER_H
#define DUALKEY_BUZZER_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    BUZ_NONE = 0,
    BUZ_KEY,      /* 2 kHz 100 ms                            */
    BUZ_DENY,     /* 1 kHz 1000 ms                           */
    BUZ_GRANT,    /* 2 kHz 100 ms, pause 50 ms, 2 kHz 100 ms */
    BUZ_ALARM,    /* 4 kHz 250 ms on / 250 ms off, repeats   */
    BUZ_SILENCE,  /* internal: stop request                  */
    BUZ__COUNT
} buzzer_pattern_t;

void buzzer_init(void);
void buzzer_play(buzzer_pattern_t p);  /* main loop; replaces the current pattern */
void buzzer_stop(void);
bool buzzer_busy(void);
void buzzer_tick_10ms(void);           /* TIM3 ISR */

#endif /* DUALKEY_BUZZER_H */
