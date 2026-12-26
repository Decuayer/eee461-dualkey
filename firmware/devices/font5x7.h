/*
 * DualKey - font5x7.h
 * Origin: own.
 * Purpose: 5x7 font table (generated, see font5x7.c) and glyph lookup.
 * Requirements: FR-6.
 */
#ifndef DUALKEY_FONT5X7_H
#define DUALKEY_FONT5X7_H

#include <stdint.h>

#define FONT5X7_FIRST  0x20u
#define FONT5X7_LAST   0x5Fu
#define FONT5X7_COUNT  (FONT5X7_LAST - FONT5X7_FIRST + 1u)
#define FONT5X7_W      5u

extern const uint8_t font5x7[FONT5X7_COUNT][FONT5X7_W];

/* Glyph columns for c; lower case is drawn as upper case, anything else as '?'. */
static inline const uint8_t *font5x7_glyph(char c)
{
    uint8_t u = (uint8_t)c;
    if ((u >= (uint8_t)'a') && (u <= (uint8_t)'z')) {
        u = (uint8_t)(u - 32u);
    }
    if ((u < FONT5X7_FIRST) || (u > FONT5X7_LAST)) {
        u = (uint8_t)'?';
    }
    return font5x7[u - FONT5X7_FIRST];
}

#endif /* DUALKEY_FONT5X7_H */
