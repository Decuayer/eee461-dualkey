/*
 * DualKey - auth.h
 * Origin: own.
 * Purpose: PIN handling: salted 32-bit FNV-1a hash, constant-time compare, wipe.
 *          Pure C, host-tested.
 * Requirements: FR-3, NFR-8 (PIN never stored or sent in plain text), proposal 7.4,
 *               T-4, T-21.
 *
 * hash = FNV-1a-32 over (salt low byte, salt high byte, 4 ASCII digits).
 * FNV-1a: h = 0x811C9DC5; for each byte: h ^= b; h *= 0x01000193 (mod 2^32).
 * Not cryptographically strong (proposal 3.4): it keeps the PIN out of flash dumps and
 * logs; 10^4 PINs can still be brute-forced from a stolen hash.
 * The compare touches every byte regardless of where they differ (no early exit), so
 * its time does not tell how many leading bytes matched.
 */
#ifndef DUALKEY_AUTH_H
#define DUALKEY_AUTH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define AUTH_FNV_OFFSET 0x811C9DC5u
#define AUTH_FNV_PRIME  0x01000193u

uint32_t fnv1a32(const uint8_t *data, size_t len, uint32_t h);

/* True if pin is exactly CFG_PIN_DIGITS ASCII digits. */
bool auth_pin_format_ok(const char *pin, size_t len);

uint32_t auth_pin_hash(const char *pin, size_t len, uint16_t salt);

/* Constant-time equality of two 32-bit hashes. */
bool auth_hash_equal(uint32_t a, uint32_t b);

/* Overwrite a secret buffer; the volatile access keeps the compiler from removing
 * it as a dead store. */
void auth_wipe(void *p, size_t n);

/* 16-bit salt from a free-running source (TIM4 µs, ADC noise); never 0. */
uint16_t auth_make_salt(uint32_t entropy);

#endif /* DUALKEY_AUTH_H */
