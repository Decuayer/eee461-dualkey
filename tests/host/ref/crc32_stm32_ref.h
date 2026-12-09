/*
 * DualKey - crc32_stm32_ref.h
 * Origin: own.
 * Purpose: PC reference model of the STM32F1 CRC unit (see crc32_stm32_ref.c).
 */
#ifndef DUALKEY_CRC32_STM32_REF_H
#define DUALKEY_CRC32_STM32_REF_H

#include <stddef.h>
#include <stdint.h>

uint32_t crc32_stm32_step(uint32_t crc, uint32_t word);
/* Byte-wise CRC-32/MPEG-2 (independent formulation, for cross-checking). */
uint32_t crc32_mpeg2_bytes(const uint8_t *data, size_t len);

#endif /* DUALKEY_CRC32_STM32_REF_H */
