/*
 * DualKey - key_debounce.h
 * Origin: own.
 * Purpose: 2-sample keypad debounce state machine (pure C, host-tested).
 * Requirements: FR-2 (debounce 20 ms, 0 missed or double keys at 5 keys/s), T-2.
 *
 * Proposal 7.4: "a key is accepted after two equal scans (20 ms) and released after
 * two empty scans". Input per 10 ms scan: KD_RAW_NONE, a key code 1..16, or
 * KD_RAW_MULTI (two or more keys down: ignored, never accepted).
 * A key is reported once per press. After acceptance nothing else is reported until
 * the pad has been empty for two scans (no roll-over: a second key pressed before
 * the first is released is ignored; a press is >= 2 scans, so at 5 keys/s presses
 * never overlap).
 */
#ifndef DUALKEY_KEY_DEBOUNCE_H
#define DUALKEY_KEY_DEBOUNCE_H

#include <stdint.h>

#define KD_RAW_NONE   0u
#define KD_RAW_MULTI  0xFFu
#define KD_SAMPLES    2u

typedef struct {
    uint8_t last_raw;   /* raw code of the previous scan */
    uint8_t count;      /* equal consecutive scans, saturates */
    uint8_t pressed;    /* accepted key still held, 0 = none  */
} key_debounce_t;

void kd_init(key_debounce_t *kd);

/* One scan. Returns the key code (1..16) when a press is accepted, else 0. */
uint8_t kd_step(key_debounce_t *kd, uint8_t raw);

/* Key code (row * 4 + col + 1) to its legend: "123A" "456B" "789C" "*0#D".
 * Returns 0 for codes outside 1..16. */
char kd_code_to_char(uint8_t code);

#endif /* DUALKEY_KEY_DEBOUNCE_H */
