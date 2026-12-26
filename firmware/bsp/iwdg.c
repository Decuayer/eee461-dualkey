/*
 * DualKey - iwdg.c
 * Origin: own (register-level, CMSIS stm32f103xb.h; no HAL_IWDG_*).
 * Purpose: IWDG on LSI: /32 -> 1.25 kHz, RLR 1249 -> 1250 counts = 1.0 s.
 * Requirements: NFR-6, T-19 (reset expected 0.8-1.7 s: LSI is 30-60 kHz).
 *
 * RM0008 19.3/19.4: KR = 0x5555 unlocks PR/RLR; PR = 3 (/32); RLR = 1249;
 * wait until SR.PVU and SR.RVU are clear (values copied to the LSI domain);
 * KR = 0xAAAA reloads; KR = 0xCCCC starts the watchdog (also turns LSI on).
 * DBGMCU_CR.DBG_IWDG_STOP (RM0008 31.16.3) freezes the counter while the core is
 * halted by the debugger, so breakpoints do not reset the board.
 * SIM_BUILD: Wokwi implements neither IWDG nor DBGMCU -> compiled out (documented
 * single switch, docs/architecture.md).
 */
#include "iwdg.h"

#include "stm32f1xx.h"

#define IWDG_KEY_UNLOCK  0x5555u
#define IWDG_KEY_RELOAD  0xAAAAu
#define IWDG_KEY_START   0xCCCCu
#define IWDG_PR_DIV32    3u
#define IWDG_RELOAD      1249u
#define IWDG_SR_WAIT     100000u   /* PVU/RVU clear within ~5 LSI periods (125 us) */

void iwdg_init(void)
{
#ifndef SIM_BUILD
    DBGMCU->CR |= DBGMCU_CR_DBG_IWDG_STOP;
    IWDG->KR = IWDG_KEY_UNLOCK;
    IWDG->PR = IWDG_PR_DIV32;
    IWDG->RLR = IWDG_RELOAD;
    for (uint32_t i = 0u; (i < IWDG_SR_WAIT) && ((IWDG->SR & (IWDG_SR_PVU | IWDG_SR_RVU)) != 0u); i++) {
    }
    IWDG->KR = IWDG_KEY_RELOAD;
    IWDG->KR = IWDG_KEY_START;
#endif
}

void iwdg_refresh(void)
{
#ifndef SIM_BUILD
    IWDG->KR = IWDG_KEY_RELOAD;
#endif
}
