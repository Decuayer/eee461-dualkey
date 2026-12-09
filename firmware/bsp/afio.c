/*
 * DualKey - afio.c
 * Origin: own (register-level, CMSIS stm32f103xb.h).
 * Purpose: SWJ_CFG = 010 (JTAG-DP disabled, SW-DP enabled).
 * Requirements: proposal 6.2.1.
 *
 * RM0008 9.4.2 AFIO_MAPR: SWJ_CFG[2:0] (bits 26:24) are write-only, a read returns
 * an undefined value. So the SWJ field is always cleared from the read-back value
 * and written explicitly; the other remap bits (all 0 = default pins for DualKey)
 * are preserved. The AFIO clock (RCC_APB2ENR.AFIOEN) must be on before the write.
 */
#include "afio.h"

#include "stm32f1xx.h"

void afio_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_AFIOEN;
    (void)RCC->APB2ENR;

    uint32_t mapr = AFIO->MAPR;
    mapr &= ~AFIO_MAPR_SWJ_CFG;                 /* drop the undefined read-back of SWJ */
    mapr |= AFIO_MAPR_SWJ_CFG_JTAGDISABLE;      /* 010: JTAG off, SWD on */
    AFIO->MAPR = mapr;
}
