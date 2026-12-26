/*
 * DualKey - ui_text.c
 * Origin: own.
 * Purpose: secret-free OLED texts, see ui_text.h.
 * Requirements: FR-6, NFR-8.
 */
#include "ui_text.h"

#include <string.h>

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

size_t ui_state_line(char *out, size_t cap, const fsm_view_t *v)
{
    static const char *const text[FS__COUNT] = {
        [FS_IDLE] = "READY", [FS_PIN_ENTRY] = "ENTER PIN", [FS_DENIED] = "DENIED",
        [FS_LOCKOUT] = "LOCKED ", [FS_UNLOCKED] = "OPEN", [FS_DOOR_ALARM] = "CLOSE DOOR!",
        [FS_ADMIN] = "A:ADD B:DEL", [FS_ADM_ADD_CARD] = "TAP NEW CARD",
        [FS_ADM_ADD_PIN1] = "NEW PIN", [FS_ADM_ADD_PIN2] = "REPEAT PIN",
        [FS_ADM_DEL] = "DELETE U", [FS_FIRST_PIN1] = "NEW MASTER PIN",
        [FS_FIRST_PIN2] = "REPEAT PIN",
    };
    if ((out == NULL) || (cap < 16u) || (v->st >= FS__COUNT)) {
        return 0u;
    }
    size_t n = strlen(text[v->st]);
    memcpy(out, text[v->st], n);
    if (v->st == FS_LOCKOUT) {
        const uint32_t s = (v->secs_left > 99u) ? 99u : v->secs_left;
        if (s >= 10u) {
            out[n++] = (char)('0' + (char)(s / 10u));
        }
        out[n++] = (char)('0' + (char)(s % 10u));
        out[n++] = 's';
    } else if ((v->st == FS_ADM_DEL) && (v->n_pin > 0u)) {
        if (v->n_pin == 2u) {
            out[n++] = (char)('0' + (char)(v->del_val / 10u));
        }
        out[n++] = (char)('0' + (char)(v->del_val % 10u));
    } else {
        /* fixed text */
    }
    out[n] = '\0';
    return n;
}
