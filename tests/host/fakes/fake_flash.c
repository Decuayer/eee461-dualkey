/*
 * DualKey - fake_flash.c
 * Origin: own.
 * Purpose: port_flash.h on RAM with STM32F1 rules (RM0008 3.3.3: a half-word can only
 *          be programmed if it reads 0xFFFF, otherwise PGERR; writing 0x0000 is the
 *          exception) and injected power loss.
 */
#include "fake_flash.h"

#include <string.h>

uint16_t g_flash[2][PORT_FLASH_PAGE_WORDS * 2u];
long g_flash_cut_after_hw = -1;
int g_flash_cut_erase;
static unsigned s_erases;

void fake_flash_reset(void)
{
    memset(g_flash, 0xFF, sizeof g_flash);
    g_flash_cut_after_hw = -1;
    g_flash_cut_erase = 0;
    s_erases = 0u;
}

unsigned fake_flash_erase_count(void) { return s_erases; }

bool port_flash_erase(uint8_t page)
{
    if (page > 1u) {
        return false;
    }
    s_erases++;
    if (g_flash_cut_erase != 0) {
        g_flash_cut_erase = 0;
        for (size_t i = 0u; i < PORT_FLASH_PAGE_WORDS; i++) {   /* first half of the page */
            g_flash[page][i] = 0xFFFFu;
        }
        return false;
    }
    memset(g_flash[page], 0xFF, sizeof g_flash[page]);
    return true;
}

bool port_flash_program(uint8_t page, const uint32_t *w, size_t n)
{
    if ((page > 1u) || (n > PORT_FLASH_PAGE_WORDS)) {
        return false;
    }
    for (size_t i = 0u; i < 2u * n; i++) {
        if (g_flash_cut_after_hw == 0) {
            return false;                              /* power lost */
        }
        if (g_flash_cut_after_hw > 0) {
            g_flash_cut_after_hw--;
        }
        const uint16_t hw = (uint16_t)(((i & 1u) == 0u) ? (w[i / 2u] & 0xFFFFu) : (w[i / 2u] >> 16));
        if ((g_flash[page][i] != 0xFFFFu) && (hw != 0u)) {
            return false;                              /* PGERR */
        }
        g_flash[page][i] = hw;
    }
    return true;
}

void port_flash_read(uint8_t page, uint32_t *w, size_t n)
{
    for (size_t i = 0u; i < n; i++) {
        w[i] = (uint32_t)g_flash[page][2u * i] | ((uint32_t)g_flash[page][2u * i + 1u] << 16);
    }
}
