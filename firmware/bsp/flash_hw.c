/*
 * DualKey - flash_hw.c
 * Origin: own (register-level, CMSIS stm32f103xb.h; no HAL_FLASH_* calls).
 * Purpose: port_flash.h on flash pages 62 (A, 0x0800F800) and 63 (B, 0x0800FC00).
 * Requirements: FR-8, T-9.
 *
 * PM0075 (STM32F10xxx flash programming manual) 2.3 / RM0008 3.3.3:
 *   unlock: FLASH_KEYR = 0x45670123 then 0xCDEF89AB (CR.LOCK clears)
 *   erase:  wait !BSY, CR.PER = 1, AR = page address, CR.STRT = 1, wait !BSY,
 *           check SR.EOP, CR.PER = 0                      (t_ERASE 20-40 ms)
 *   program: CR.PG = 1, one 16-bit write per half-word, wait !BSY, check
 *           SR.PGERR / SR.WRPRTERR, CR.PG = 0             (t_PROG 40-70 us)
 *   lock again: CR.LOCK = 1. Status flags are cleared by writing 1.
 * The HSI must be running for erase/program (RM0008 3.3.3): it is kept on in
 * SystemClock_Config. Instruction fetches from flash stall during an erase, so the
 * whole CPU (incl. interrupts) pauses for up to 40 ms: only done for admin saves
 * (proposal 7.3 budgets <= 76 ms); IWDG (1 s) is not at risk.
 * Waits are bounded with TIM4 time as a second line of defence.
 * SIM_BUILD: Wokwi does not model the flash controller -> RAM-backed pages (content is
 * lost at reset; documented in docs/architecture.md D1).
 */
#include "port_flash.h"

#include <string.h>

#include "stm32f1xx.h"
#include "ts_tim4.h"

#ifndef SIM_BUILD

#define FLASH_UNLOCK_KEY1  0x45670123u
#define FLASH_UNLOCK_KEY2  0xCDEF89ABu
#define ERASE_WAIT_US      100000u
#define PROG_WAIT_US       1000u

extern const uint32_t _user_page_a[];     /* linker/STM32F103C8Tx_FLASH.ld */
extern const uint32_t _user_page_b[];

static uint32_t page_addr(uint8_t page)
{
    return (page == 0u) ? (uint32_t)(uintptr_t)_user_page_a : (uint32_t)(uintptr_t)_user_page_b;
}

static bool wait_ready(uint32_t limit_us)
{
    const uint32_t t0 = ts_now_us();
    while ((FLASH->SR & FLASH_SR_BSY) != 0u) {
        if ((uint32_t)(ts_now_us() - t0) > limit_us) {
            return false;
        }
    }
    return true;
}

static void unlock(void)
{
    if ((FLASH->CR & FLASH_CR_LOCK) != 0u) {
        FLASH->KEYR = FLASH_UNLOCK_KEY1;
        FLASH->KEYR = FLASH_UNLOCK_KEY2;
    }
    FLASH->SR = FLASH_SR_EOP | FLASH_SR_PGERR | FLASH_SR_WRPRTERR;
}

static void lock(void)
{
    FLASH->CR &= ~(FLASH_CR_PER | FLASH_CR_PG);
    FLASH->CR |= FLASH_CR_LOCK;
}

bool port_flash_erase(uint8_t page)
{
    if (page > 1u) {
        return false;
    }
    unlock();
    bool ok = wait_ready(ERASE_WAIT_US);
    if (ok) {
        FLASH->CR |= FLASH_CR_PER;
        FLASH->AR = page_addr(page);
        FLASH->CR |= FLASH_CR_STRT;
        ok = wait_ready(ERASE_WAIT_US) && ((FLASH->SR & FLASH_SR_EOP) != 0u) &&
             ((FLASH->SR & FLASH_SR_WRPRTERR) == 0u);
    }
    lock();
    if (ok) {                                   /* blank check */
        const volatile uint32_t *p = (const volatile uint32_t *)page_addr(page);
        for (uint32_t i = 0u; i < PORT_FLASH_PAGE_WORDS; i++) {
            if (p[i] != 0xFFFFFFFFu) {
                return false;
            }
        }
    }
    return ok;
}

bool port_flash_program(uint8_t page, const uint32_t *w, size_t n)
{
    if ((page > 1u) || (n > PORT_FLASH_PAGE_WORDS)) {
        return false;
    }
    unlock();
    bool ok = wait_ready(PROG_WAIT_US);
    FLASH->CR |= FLASH_CR_PG;
    volatile uint16_t *dst = (volatile uint16_t *)page_addr(page);
    for (size_t i = 0u; ok && (i < 2u * n); i++) {
        const uint32_t word = w[i / 2u];
        dst[i] = (uint16_t)(((i & 1u) == 0u) ? (word & 0xFFFFu) : (word >> 16));
        ok = wait_ready(PROG_WAIT_US) &&
             ((FLASH->SR & (FLASH_SR_PGERR | FLASH_SR_WRPRTERR)) == 0u);
    }
    lock();
    return ok;
}

void port_flash_read(uint8_t page, uint32_t *w, size_t n)
{
    const volatile uint32_t *src = (const volatile uint32_t *)page_addr(page);
    for (size_t i = 0u; (i < n) && (i < PORT_FLASH_PAGE_WORDS); i++) {
        w[i] = src[i];
    }
}

#else /* SIM_BUILD: RAM-backed pages */

static uint32_t s_ram[2][PORT_FLASH_PAGE_WORDS];
static bool s_init;

static void ram_init(void)
{
    if (!s_init) {
        memset(s_ram, 0xFF, sizeof s_ram);
        s_init = true;
    }
}

bool port_flash_erase(uint8_t page)
{
    ram_init();
    if (page > 1u) {
        return false;
    }
    memset(s_ram[page], 0xFF, sizeof s_ram[page]);
    return true;
}

bool port_flash_program(uint8_t page, const uint32_t *w, size_t n)
{
    ram_init();
    if ((page > 1u) || (n > PORT_FLASH_PAGE_WORDS)) {
        return false;
    }
    memcpy(s_ram[page], w, n * sizeof(uint32_t));
    return true;
}

void port_flash_read(uint8_t page, uint32_t *w, size_t n)
{
    ram_init();
    memcpy(w, s_ram[page], ((n < PORT_FLASH_PAGE_WORDS) ? n : PORT_FLASH_PAGE_WORDS) * sizeof(uint32_t));
}

#endif
