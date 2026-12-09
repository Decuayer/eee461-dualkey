/*
 * DualKey - port_flash.h
 * Origin: own.
 * Purpose: the two 1 KB user-table flash pages (0 = A = page 62, 1 = B = page 63).
 *          Target: bsp/flash_hw.c (register-level; RAM-backed in SIM_BUILD).
 *          Host: tests/host/fakes/fake_flash.c (flash semantics + power-loss injection).
 * Requirements: FR-8, T-9.
 */
#ifndef DUALKEY_PORT_FLASH_H
#define DUALKEY_PORT_FLASH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define PORT_FLASH_PAGE_WORDS 256u     /* 1 KB */

bool port_flash_erase(uint8_t page);
/* Program n words from the page start (page must be erased). False on error. */
bool port_flash_program(uint8_t page, const uint32_t *w, size_t n);
void port_flash_read(uint8_t page, uint32_t *w, size_t n);

#endif /* DUALKEY_PORT_FLASH_H */
