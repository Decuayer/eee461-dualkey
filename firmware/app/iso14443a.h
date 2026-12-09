/*
 * DualKey - iso14443a.h
 * Origin: own (from ISO/IEC 14443-3:2018 type A sections 6.4-6.5 and NXP AN10927
 *         "MIFARE product and handling of UIDs"; no copied code).
 * Purpose: card UID read: REQA -> anticollision -> SELECT per cascade level with BCC
 *          and CRC_A checks, HLTA. Pure C over port_pcd.h, host-tested with a fake card.
 * Requirements: FR-1 (4- or 7-byte UID), T-1, NFR-8.
 */
#ifndef DUALKEY_ISO14443A_H
#define DUALKEY_ISO14443A_H

#include <stddef.h>
#include <stdint.h>

#define PICC_UID_MAX 10u

typedef struct {
    uint8_t len;                 /* 4, 7 or 10 */
    uint8_t b[PICC_UID_MAX];
    uint8_t sak;                 /* final SAK (0x08 MIFARE Classic 1K, 0x00 Ultralight) */
} picc_uid_t;

typedef enum {
    PICC_OK = 0,
    PICC_NO_CARD,                /* nothing answered REQA (or the card left)  */
    PICC_COLLISION,              /* two cards in the field: retried next poll */
    PICC_ERR_BCC,                /* UID check byte wrong                      */
    PICC_ERR_CRC,                /* SAK CRC_A wrong                           */
    PICC_ERR_PROTO,              /* wrong length / cascade tag / reader error */
} picc_status_t;

/* CRC_A (ISO/IEC 14443-3 Annex B): init 0x6363, poly 0x1021 reflected (0x8408), no
 * final XOR; sent low byte first. Check value of "123456789" = 0xBF05. */
uint16_t iso14443a_crc(const uint8_t *data, size_t len);

/* Read the UID of one card in the field. On PICC_OK *uid is complete. */
picc_status_t picc_read_uid(picc_uid_t *uid);

/* HLTA: the card stays silent to REQA until it leaves the field (no double reads
 * while it rests on the reader). No answer is the expected result. */
void picc_halt(void);

#endif /* DUALKEY_ISO14443A_H */
