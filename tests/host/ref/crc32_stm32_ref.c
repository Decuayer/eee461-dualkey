/*
 * DualKey - crc32_stm32_ref.c
 * Origin: own.
 * Purpose: PC reference model of the STM32F1 CRC unit (port_crc32.h), used by host
 *          tests and as the CRC backend of host fakes (user_store tests).
 * Requirements: FR-8.
 */
#include "crc32_stm32_ref.h"

#include "port_crc32.h"

uint32_t crc32_stm32_step(uint32_t crc, uint32_t word)
{
    crc ^= word;
    for (unsigned b = 0u; b < 32u; b++) {
        crc = ((crc & 0x80000000u) != 0u) ? ((crc << 1) ^ 0x04C11DB7u) : (crc << 1);
    }
    return crc;
}

uint32_t port_crc32_words(const uint32_t *words, size_t n_words)
{
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0u; i < n_words; i++) {
        crc = crc32_stm32_step(crc, words[i]);
    }
    return crc;
}

uint32_t crc32_mpeg2_bytes(const uint8_t *data, size_t len)
{
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0u; i < len; i++) {
        crc ^= (uint32_t)data[i] << 24;
        for (unsigned b = 0u; b < 8u; b++) {
            crc = ((crc & 0x80000000u) != 0u) ? ((crc << 1) ^ 0x04C11DB7u) : (crc << 1);
        }
    }
    return crc;
}
