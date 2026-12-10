/*
 * DualKey - stack_mark.h
 * Origin: own.
 * Purpose: stack watermark: free RAM is painted with 0xA5 at start-up, the deepest stack
 *          use is the part that was overwritten.
 * Requirements: NFR-9, T-22.
 */
#ifndef DUALKEY_STACK_MARK_H
#define DUALKEY_STACK_MARK_H

#include <stdint.h>

/* Very first call in main(): paints from the end of .bss up to just below the SP. */
void stack_paint(void);
/* Deepest stack use in bytes since stack_paint() (from _estack down). */
uint32_t stack_used_bytes(void);

/* Refreshed once per second by main; read it with the debugger for T-22. */
extern volatile uint32_t g_stack_used;

#endif /* DUALKEY_STACK_MARK_H */
