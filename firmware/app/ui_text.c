/*
 * DualKey - ui_text.c
 * Origin: own.
 * Purpose: secret-free OLED texts, see ui_text.h.
 * Requirements: FR-6, NFR-8.
 */
#include "ui_text.h"

size_t ui_pin_field(char *out, size_t cap, uint8_t entered, uint8_t digits)
{
    if ((out == NULL) || (digits == 0u) || (cap < (2u * (size_t)digits))) {
        if ((out != NULL) && (cap > 0u)) {
            out[0] = '\0';
        }
        return 0u;
    }
    if (entered > digits) {
        entered = digits;
    }
    size_t k = 0u;
    for (uint8_t i = 0u; i < digits; i++) {
        if (i > 0u) {
            out[k++] = ' ';
        }
        out[k++] = (i < entered) ? '*' : '_';
    }
    out[k] = '\0';
    return k;
}
