/*
 * DualKey - fake_buzzer.h
 * Origin: own.
 * Purpose: host fake of port_buzzer.h (see fake_buzzer.c).
 */
#ifndef DUALKEY_FAKE_BUZZER_H
#define DUALKEY_FAKE_BUZZER_H

#include <stdint.h>

#define FAKE_TONE_MAX 64u

typedef struct {
    unsigned tick;
    uint16_t arr;
} fake_tone_t;

extern fake_tone_t fake_tones[FAKE_TONE_MAX];
extern unsigned    fake_tone_count;
extern unsigned    fake_buzzer_now;
extern uint16_t    fake_buzzer_arr;

void fake_buzzer_reset(void);

#endif /* DUALKEY_FAKE_BUZZER_H */
