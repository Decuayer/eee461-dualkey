/*
 * DualKey - oled_fb.c
 * Origin: own.
 * Purpose: frame buffer text rendering, see oled_fb.h.
 * Requirements: FR-6, T-7.
 */
#include "oled_fb.h"

#include <stddef.h>
#include <string.h>

#include "font5x7.h"

void fb_init(oled_fb_t *fb)
{
    memset(fb->px, 0, sizeof fb->px);
    fb->dirty = 0xFFu;
}

/* 7-bit glyph column -> 14 bits, each pixel doubled vertically. */
static uint16_t stretch2(uint8_t col)
{
    uint16_t v = 0u;
    for (uint32_t b = 0u; b < 8u; b++) {
        if ((col & (1u << b)) != 0u) {
            v = (uint16_t)(v | (3u << (2u * b)));
        }
    }
    return v;
}

bool fb_line(oled_fb_t *fb, uint8_t page, uint8_t scale, fb_align_t align, const char *text)
{
    if ((fb == NULL) || (text == NULL) || ((scale != 1u) && (scale != 2u)) ||
        (page >= OLED_PAGES) || ((scale == 2u) && (page >= (OLED_PAGES - 1u)))) {
        return false;
    }
    const size_t max_chars = (scale == 1u) ? OLED_COLS_S1 : OLED_COLS_S2;
    size_t n = strlen(text);
    if (n > max_chars) {
        n = max_chars;
    }
    const uint32_t cell = OLED_CELL_W * scale;
    uint32_t x = 0u;
    if ((align == FB_ALIGN_CENTER) && (n > 0u)) {
        const uint32_t width = (uint32_t)n * cell - scale;     /* no gap after last */
        x = (OLED_W - width) / 2u;
    }

    uint8_t rows[2][OLED_W];
    memset(rows, 0, sizeof rows);
    for (size_t i = 0u; i < n; i++) {
        const uint8_t *g = font5x7_glyph(text[i]);
        for (uint32_t c = 0u; c < FONT5X7_W; c++) {
            if (scale == 1u) {
                rows[0][x + c] = g[c];
            } else {
                const uint16_t v = stretch2(g[c]);
                for (uint32_t d = 0u; d < 2u; d++) {
                    rows[0][x + 2u * c + d] = (uint8_t)(v & 0xFFu);
                    rows[1][x + 2u * c + d] = (uint8_t)(v >> 8);
                }
            }
        }
        x += cell;
    }

    for (uint32_t p = 0u; p < scale; p++) {
        uint8_t *dst = fb->px[page + p];
        if (memcmp(dst, rows[p], OLED_W) != 0) {
            memcpy(dst, rows[p], OLED_W);
            fb->dirty = (uint8_t)(fb->dirty | (1u << (page + p)));
        }
    }
    return true;
}
