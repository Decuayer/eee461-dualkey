/*
 * DualKey - fake_buzzer.c
 * Origin: own.
 * Purpose: host fake of port_buzzer.h: records every tone change with the tick
 *          number at which it happened (tests set fake_buzzer_now).
 */
#include "fake_buzzer.h"

#include "port_buzzer.h"

fake_tone_t fake_tones[FAKE_TONE_MAX];
unsigned    fake_tone_count;
unsigned    fake_buzzer_now;
uint16_t    fake_buzzer_arr;

void fake_buzzer_reset(void)
{
    fake_tone_count = 0u;
    fake_buzzer_now = 0u;
    fake_buzzer_arr = 0u;
}

void port_buzzer_tone(uint16_t arr)
{
    fake_buzzer_arr = arr;
    if (fake_tone_count < FAKE_TONE_MAX) {
        fake_tones[fake_tone_count].tick = fake_buzzer_now;
        fake_tones[fake_tone_count].arr = arr;
        fake_tone_count++;
    }
}
