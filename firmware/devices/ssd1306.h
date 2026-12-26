/*
 * DualKey - ssd1306.h
 * Origin: own.
 * Purpose: SSD1306 128x64 OLED over I2C1 (address 0x3C): init, page flush, power.
 * Requirements: FR-6 (masked PIN screen), T-7 (key -> '*' < 100 ms).
 */
#ifndef DUALKEY_SSD1306_H
#define DUALKEY_SSD1306_H

#include <stdbool.h>

#include "oled_fb.h"

#define SSD1306_ADDR7  0x3Cu

/* Needs i2c1_init(). Clears fb and the display (fb is the caller's 1 KB buffer: no
 * second copy on the 2 KB stack). False if the display did not ACK (the system runs
 * without it). */
bool ssd1306_init(oled_fb_t *fb);

/* Send every dirty page of fb (blocking, <= 3 ms per page), clear its dirty bits.
 * Ends the T-7 probe pulse after the last byte. Returns false on a bus error. */
bool ssd1306_flush(oled_fb_t *fb);

/* Display on/off (charge pump stays configured). For the 30 s idle blank. */
bool ssd1306_power(bool on);

#endif /* DUALKEY_SSD1306_H */
