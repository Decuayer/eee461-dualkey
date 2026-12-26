/*
 * DualKey - leds.h
 * Origin: own.
 * Purpose: red (PB4, locked/denied) and green (PB5, granted) status LEDs.
 * Requirements: FR-7 (visual feedback, T-8).
 */
#ifndef DUALKEY_LEDS_H
#define DUALKEY_LEDS_H

#include <stdbool.h>

void leds_init(void);          /* after afio_init(): PB4 is NJTRST after reset */
void led_red(bool on);
void led_green(bool on);

#endif /* DUALKEY_LEDS_H */
