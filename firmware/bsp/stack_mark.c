/*
 * DualKey - stack_mark.c
 * Origin: own.
 * Purpose: 0xA5 stack watermark, see stack_mark.h.
 * Requirements: NFR-9, T-22.
 */
#include "stack_mark.h"

#include "stm32f1xx.h"

#define PAINT       0xA5A5A5A5u
#define SP_MARGIN   64u              /* frame of stack_paint() itself */

extern uint32_t _end;                /* linker: first free RAM word after .bss */
extern uint32_t _estack;             /* linker: top of RAM                     */

volatile uint32_t g_stack_used;

void stack_paint(void)
{
    const uintptr_t stop = (uintptr_t)__get_MSP() - SP_MARGIN;
    for (volatile uint32_t *p = &_end; (uintptr_t)p < stop; p++) {
        *p = PAINT;
    }
}

uint32_t stack_used_bytes(void)
{
    const uint32_t *p = &_end;
    while (((uintptr_t)p < (uintptr_t)&_estack) && (*p == PAINT)) {
        p++;
    }
    return (uint32_t)((uintptr_t)&_estack - (uintptr_t)p);
}
