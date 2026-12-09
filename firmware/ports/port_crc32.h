/*
 * DualKey - port_crc32.h
 * Origin: own.
 * Purpose: CRC-32 over 32-bit words for the user table (target: bsp/crc_hw.c,
 *          the STM32 CRC unit; host: tests/host/ref/crc32_stm32_ref.c).
 * Requirements: FR-8 (CRC-32 integrity check), T-9.
 *
 * Algorithm = STM32F1 CRC unit: poly 0x04C11DB7, init 0xFFFFFFFF, no input/output
 * reflection, no final XOR, fed one 32-bit word at a time MSB first. This equals
 * CRC-32/MPEG-2 over the words' bytes in big-endian order. It is NOT zlib crc32().
 */
#ifndef DUALKEY_PORT_CRC32_H
#define DUALKEY_PORT_CRC32_H

#include <stddef.h>
#include <stdint.h>

uint32_t port_crc32_words(const uint32_t *words, size_t n_words);

#endif /* DUALKEY_PORT_CRC32_H */
