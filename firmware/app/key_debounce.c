/*
 * DualKey - key_debounce.c
 * Origin: own.
 * Purpose: 2-sample keypad debounce, see key_debounce.h.
 * Requirements: FR-2, T-2.
 */
#include "key_debounce.h"

#include <stddef.h>

static const char k_legend[16] = {
    '1', '2', '3', 'A',
    '4', '5', '6', 'B',
    '7', '8', '9', 'C',
    '*', '0', '#', 'D',
};

void kd_init(key_debounce_t *kd)
{
    kd->last_raw = KD_RAW_NONE;
    kd->count = KD_SAMPLES;       /* start as "stably empty" */
    kd->pressed = 0u;
}

uint8_t kd_step(key_debounce_t *kd, uint8_t raw)
{
    if (raw == kd->last_raw) {
        if (kd->count < 0xFFu) {
            kd->count++;
        }
    } else {
        kd->last_raw = raw;
        kd->count = 1u;
    }
    if (kd->count < KD_SAMPLES) {
        return 0u;
    }
    if (kd->pressed == 0u) {
        if ((raw != KD_RAW_NONE) && (raw != KD_RAW_MULTI) && (raw <= 16u)) {
            kd->pressed = raw;
            return raw;
        }
    } else if (raw == KD_RAW_NONE) {
        kd->pressed = 0u;
    }
    return 0u;
}

char kd_code_to_char(uint8_t code)
{
    if ((code == 0u) || (code > 16u)) {
        return '\0';
    }
    return k_legend[code - 1u];
}
