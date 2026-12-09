/*
 * DualKey - oled_fb.h
 * Origin: own.
 * Purpose: 128x64 monochrome frame buffer in SSD1306 page layout, text lines with
 *          per-page dirty tracking (pure C, host-tested).
 * Requirements: FR-6 (masked PIN on the OLED), T-7 (< 100 ms key -> '*'), NFR-8.
 *
 * Layout: 8 pages x 128 columns, one byte = 8 vertical pixels, bit 0 = top.
 * A text cell is 6 x 8 px (5 x 7 glyph + 1 px gap), 21 characters per line.
 * Scale 2 doubles the glyph in both directions (12 x 16 px, 10 characters, two pages).
 * Only pages whose bytes really changed are marked dirty, so a typical key press
 * sends 1-2 pages (128 B each, ~3 ms at 400 kHz) instead of the whole 1 KB frame.
 */
#ifndef DUALKEY_OLED_FB_H
#define DUALKEY_OLED_FB_H

#include <stdbool.h>
#include <stdint.h>

#define OLED_W       128u
#define OLED_PAGES   8u
#define OLED_CELL_W  6u
#define OLED_COLS_S1 (OLED_W / OLED_CELL_W)          /* 21 */
#define OLED_COLS_S2 (OLED_W / (2u * OLED_CELL_W))   /* 10 */

typedef enum { FB_ALIGN_LEFT = 0, FB_ALIGN_CENTER } fb_align_t;

typedef struct {
    uint8_t px[OLED_PAGES][OLED_W];
    uint8_t dirty;                 /* bit p = page p must be sent */
} oled_fb_t;

void fb_init(oled_fb_t *fb);       /* all black, every page dirty */

/* Replace a whole text line. scale 1 uses page `page`; scale 2 uses `page` and
 * `page + 1` (page <= 6). Text longer than the line is cut. Marks the pages dirty only
 * if their content changed. Returns false on bad arguments. */
bool fb_line(oled_fb_t *fb, uint8_t page, uint8_t scale, fb_align_t align, const char *text);

static inline bool fb_page_dirty(const oled_fb_t *fb, uint8_t page)
{
    return ((fb->dirty >> page) & 1u) != 0u;
}

#endif /* DUALKEY_OLED_FB_H */
