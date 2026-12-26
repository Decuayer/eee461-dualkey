/*
 * DualKey - spi1.h
 * Origin: own.
 * Purpose: SPI1 master for the MFRC522 (HAL init + byte transfer only), software NSS.
 * Requirements: FR-1, T-1.
 */
#ifndef DUALKEY_SPI1_H
#define DUALKEY_SPI1_H

#include <stdbool.h>
#include <stdint.h>

bool spi1_init(void);

/* NSS low, n bytes full duplex (rx may be NULL), NSS high. False on HAL timeout. */
bool spi1_xfer(const uint8_t *tx, uint8_t *rx, uint16_t n);

#endif /* DUALKEY_SPI1_H */
