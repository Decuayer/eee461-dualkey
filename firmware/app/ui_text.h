/*
 * DualKey - ui_text.h
 * Origin: own.
 * Purpose: text for OLED screens that must never reveal secrets (pure C, host-tested).
 * Requirements: FR-6 (PIN shown as '*'), NFR-8 (PIN never in plain text).
 */
#ifndef DUALKEY_UI_TEXT_H
#define DUALKEY_UI_TEXT_H

#include <stddef.h>
#include <stdint.h>

#include "access_fsm.h"

/* PIN entry field: one '*' per entered digit, '_' for each missing one, separated by
 * spaces: entered 2 of 4 -> "* * _ _". It takes only the COUNT of digits, so it cannot
 * leak a digit by construction. entered is clamped to digits. cap >= 2 * digits.
 * Returns the length, or 0 if cap is too small or digits is 0. */
size_t ui_pin_field(char *out, size_t cap, uint8_t entered, uint8_t digits);

/* Middle OLED line for an FSM state (FR-6): what the user should do now. Never takes
 * key values; LOCKOUT gets the remaining seconds ("LOCKED 27s"). Returns the length. */
size_t ui_state_line(char *out, size_t cap, const fsm_view_t *v);

#endif /* DUALKEY_UI_TEXT_H */
