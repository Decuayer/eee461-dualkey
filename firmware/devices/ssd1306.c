/*
 * DualKey - ssd1306.c
 * Origin: own (command sequence from the Solomon Systech SSD1306 datasheet Rev 1.1,
 *         sections 9-10 and the "Software initialization" flow chart; no copied code).
 * Purpose: SSD1306 init and page-wise frame buffer transfer.
 * Requirements: FR-6, T-7.
 *
 * Transfer: page addressing mode (20h = 02h). For each dirty page: B0h+page, column
 * low nibble 00h, high nibble 10h, then 128 data bytes with control byte 40h.
 * Full frame = 8 x (3 + 128) bytes ~ 24 ms at 400 kHz (proposal 7.3 budgets 24 ms of
 * blocking). Decision D12: blocking transfer on hardware too, only changed pages.
 */
#include "ssd1306.h"

#include <stdint.h>

#include "i2c1.h"
#include "testpin.h"

#define CTRL_CMD   0x00u
#define CTRL_DATA  0x40u

static const uint8_t k_init[] = {
    0xAE,         /* display off */
    0xD5, 0x80,   /* clock divide ratio / oscillator frequency (reset value) */
    0xA8, 0x3F,   /* multiplex ratio 64 */
    0xD3, 0x00,   /* display offset 0 */
    0x40,         /* start line 0 */
    0x8D, 0x14,   /* charge pump on (module runs from 3.3 V, no external VCC) */
    0x20, 0x02,   /* page addressing mode */
    0xA1,         /* segment remap + COM scan remapped (C8): normal orientation of */
    0xC8,         /* the common 0.96 inch modules, pins at the top, origin top-left */
    0xDA, 0x12,   /* COM pins: alternative configuration, 128x64 */
    0x81, 0xCF,   /* contrast */
    0xD9, 0xF1,   /* pre-charge period for internal charge pump */
    0xDB, 0x40,   /* VCOMH deselect level */
    0xA4,         /* display follows RAM */
    0xA6,         /* normal (not inverted) */
    0x2E,         /* scrolling off */
};

bool ssd1306_init(oled_fb_t *fb)
{
    fb_init(fb);                         /* black, all pages dirty */
    if (!i2c1_write(SSD1306_ADDR7, CTRL_CMD, k_init, (uint16_t)sizeof k_init)) {
        return false;
    }
    if (!ssd1306_flush(fb)) {            /* display RAM is random after power-up */
        return false;
    }
    return ssd1306_power(true);
}

bool ssd1306_flush(oled_fb_t *fb)
{
    bool ok = true;
    for (uint8_t p = 0u; p < OLED_PAGES; p++) {
        if (!fb_page_dirty(fb, p)) {
            continue;
        }
        const uint8_t addr[3] = { (uint8_t)(0xB0u + p), 0x00u, 0x10u };
        if (i2c1_write(SSD1306_ADDR7, CTRL_CMD, addr, 3u) &&
            i2c1_write(SSD1306_ADDR7, CTRL_DATA, fb->px[p], OLED_W)) {
            fb->dirty = (uint8_t)(fb->dirty & ~(1u << p));
        } else {
            ok = false;                  /* page stays dirty, retried next pass */
        }
    }
    TP_T7_CLR();                         /* T-7: last OLED byte sent */
    return ok;
}

bool ssd1306_power(bool on)
{
    const uint8_t cmd = on ? 0xAFu : 0xAEu;
    return i2c1_write(SSD1306_ADDR7, CTRL_CMD, &cmd, 1u);
}
