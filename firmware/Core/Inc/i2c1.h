/*
 * DualKey - i2c1.h
 * Origin: own.
 * Purpose: I2C1 400 kHz master for the SSD1306 (HAL init + byte transfer only).
 * Requirements: FR-6, T-7.
 */
#ifndef DUALKEY_I2C1_H
#define DUALKEY_I2C1_H

#include <stdbool.h>
#include <stdint.h>

/* Bus recovery + HAL init. False if the peripheral could not be initialised. */
bool i2c1_init(void);

/* START, addr7 + W, ctrl byte, n data bytes, STOP (blocking, bounded by a timeout).
 * False on NACK / timeout (display missing). */
bool i2c1_write(uint8_t addr7, uint8_t ctrl, const uint8_t *data, uint16_t n);

#endif /* DUALKEY_I2C1_H */
