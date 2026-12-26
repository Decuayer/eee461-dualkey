/*
 * DualKey - fake_flash.h
 * Origin: own.
 * Purpose: two 1 KB flash pages with STM32F1 semantics and power-loss injection.
 */
#ifndef DUALKEY_FAKE_FLASH_H
#define DUALKEY_FAKE_FLASH_H

#include <stdint.h>

#include "port_flash.h"

extern uint16_t g_flash[2][PORT_FLASH_PAGE_WORDS * 2u];   /* half-words */
/* < 0: no fault. >= 0: power is lost after that many more half-word programs
 * (the next program call returns false and leaves the rest unwritten). */
extern long g_flash_cut_after_hw;
/* 1: the next erase is cut halfway (first half erased, rest unchanged), returns false. */
extern int g_flash_cut_erase;

void fake_flash_reset(void);        /* both pages erased, no faults */
unsigned fake_flash_erase_count(void);

#endif /* DUALKEY_FAKE_FLASH_H */
