/*
 * DualKey - crc_hw.c
 * Origin: own (register-level, CMSIS stm32f103xb.h; no HAL_CRC_*).
 * Purpose: port_crc32.h on the STM32F1 CRC calculation unit.
 * Requirements: FR-8, T-9.
 *
 * RM0008 4 (CRC calculation unit): RCC_AHBENR.CRCEN; CRC_CR.RESET loads
 * 0xFFFFFFFF into DR; each write to CRC_DR feeds one 32-bit word (4 AHB cycles);
 * reading CRC_DR returns the result. Reset before every computation so a
 * previous, unrelated calculation cannot leak in. Not used from ISRs.
 */
#include "port_crc32.h"

#include "stm32f1xx.h"

uint32_t port_crc32_words(const uint32_t *words, size_t n_words)
{
    RCC->AHBENR |= RCC_AHBENR_CRCEN;
    (void)RCC->AHBENR;
    CRC->CR = CRC_CR_RESET;
    for (size_t i = 0u; i < n_words; i++) {
        CRC->DR = words[i];
    }
    return CRC->DR;
}
