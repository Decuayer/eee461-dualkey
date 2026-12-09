/*
 * DualKey - mfrc522.h
 * Origin: own.
 * Purpose: NXP MFRC522 reader on SPI1: reset, configuration, and the port_pcd.h
 *          frame exchange used by app/iso14443a.
 * Requirements: FR-1 (range >= 3 cm, read < 200 ms, poll 100 ms), T-1.
 */
#ifndef DUALKEY_MFRC522_H
#define DUALKEY_MFRC522_H

#include <stdbool.h>
#include <stdint.h>

/* Needs spi1_init() and ts_tim4_init(). Hard reset (PB0), soft reset, timer 5 ms,
 * 100 % ASK, CRC preset 6363h, RX gain 48 dB, antenna on. *version = VersionReg
 * (0x91 / 0x92 genuine, 0x88 / 0xB2 / 0x12 common clones). False if no reader
 * answers (VersionReg 0x00 or 0xFF) or the soft reset does not finish. */
bool mfrc522_init(uint8_t *version);

#endif /* DUALKEY_MFRC522_H */
