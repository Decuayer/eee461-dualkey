/*
 * DualKey - user_store.h
 * Origin: own.
 * Purpose: user table (20 users) in flash pages A/B with CRC-32 and a sequence number.
 *          Pure C over port_flash.h + port_crc32.h, host-tested with a fake flash.
 * Requirements: FR-8 (20 users, CRC-32, kept after power loss), FR-9, NFR-8, O5, T-9.
 *
 * Image (84 words = 336 B, proposal 7.4), little-endian words:
 *   w0  magic 0x31554B44 ("DKU1")
 *   w1  version (bits 0-15) = 1, count of used records (bits 16-31)
 *   w2  sequence (incremented on every save)
 *   w3  CRC-32 (STM32 CRC unit, port_crc32_words) of all 84 words with w3 read as 0
 *   w4.. 20 records x 4 words:
 *     +0 uid_len (byte 0), uid[0..2] (bytes 1-3)
 *     +1 uid[3..6]
 *     +2 PIN hash (salted FNV-1a, never the PIN)
 *     +3 salt (bits 0-15), flags (bits 16-23: bit0 USED, bit1 MASTER), reserved (24-31)
 * Power-loss safety: a save always writes the page that is NOT active (erase, program,
 * read back, verify CRC); only then does it become active. A loss during the save
 * leaves the old page intact. At boot both pages are checked and the valid one with
 * the newer sequence (wrap-safe) is used. The user index (U00..U19) is the slot number.
 */
#ifndef DUALKEY_USER_STORE_H
#define DUALKEY_USER_STORE_H

#include <stdbool.h>
#include <stdint.h>

#include "config.h"

#define US_MAGIC        0x31554B44u
#define US_VERSION      1u
#define US_WORDS        (4u + 4u * CFG_MAX_USERS)      /* 84 */
#define US_UID_MAX      7u
#define US_FLAG_USED    0x01u
#define US_FLAG_MASTER  0x02u
#define US_PAGE_NONE    0xFFu

typedef struct {
    uint8_t  uid_len;
    uint8_t  uid[US_UID_MAX];
    uint32_t pin_hash;
    uint16_t salt;
    uint8_t  flags;
} user_rec_t;

typedef struct {
    user_rec_t rec[CFG_MAX_USERS];
    uint32_t   seq;
    uint8_t    active;          /* 0 = A, 1 = B, US_PAGE_NONE before the first save */
} user_store_t;

typedef enum {
    US_LOAD_PAGE_A = 0,
    US_LOAD_PAGE_B,
    US_LOAD_EMPTY,              /* both pages erased: first boot            */
    US_LOAD_CRC_FAIL,           /* neither page valid but not erased: empty */
} us_load_t;

typedef enum {
    US_OK = 0,
    US_ERR_FULL,
    US_ERR_DUP,
    US_ERR_RANGE,               /* bad index / UID length / empty slot       */
    US_ERR_FLASH,               /* erase/program/verify failed, RAM reverted */
} us_err_t;

us_load_t us_load(user_store_t *us);

/* Index of the record with this UID, or -1. */
int us_find(const user_store_t *us, const uint8_t *uid, uint8_t uid_len);

/* Add in the first free slot and save. *idx = slot. Duplicate UID -> US_ERR_DUP. */
us_err_t us_add(user_store_t *us, const uint8_t *uid, uint8_t uid_len,
                uint32_t pin_hash, uint16_t salt, bool master, uint8_t *idx);
us_err_t us_delete(user_store_t *us, uint8_t idx);

uint8_t us_count(const user_store_t *us);
bool    us_used(const user_store_t *us, uint8_t idx);
bool    us_is_master(const user_store_t *us, uint8_t idx);
const user_rec_t *us_get(const user_store_t *us, uint8_t idx);

/* Serialisation, exposed for tests. */
void us_encode(const user_store_t *us, uint32_t img[US_WORDS]);
bool us_decode(const uint32_t img[US_WORDS], user_store_t *us);   /* checks all */

#endif /* DUALKEY_USER_STORE_H */
