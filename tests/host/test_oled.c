/*
 * DualKey - test_oled.c
 * Origin: own.
 * Purpose: host tests for the 5x7 font table, frame buffer text lines and the masked
 *          PIN field.
 * Requirements: FR-6, T-7, NFR-8.
 */
#include <string.h>

#include "check.h"
#include "font5x7.h"
#include "oled_fb.h"
#include "ui_text.h"

static void test_font_table(void)
{
    for (uint32_t i = 0u; i < FONT5X7_COUNT; i++) {
        for (uint32_t c = 0u; c < FONT5X7_W; c++) {
            CHECK((font5x7[i][c] & 0x80u) == 0u);          /* 7 rows only */
        }
    }
    const uint8_t zero[5] = { 0x3E, 0x51, 0x49, 0x45, 0x3E };   /* from the glyph art */
    CHECK(memcmp(font5x7_glyph('0'), zero, 5u) == 0);
    CHECK(font5x7_glyph('a') == font5x7_glyph('A'));
    CHECK(font5x7_glyph('~') == font5x7_glyph('?'));
    CHECK(font5x7_glyph('\n') == font5x7_glyph('?'));
    const uint8_t blank[5] = { 0, 0, 0, 0, 0 };
    CHECK(memcmp(font5x7_glyph(' '), blank, 5u) == 0);
    for (char d = '0'; d <= '9'; d++) {                      /* digits are distinct */
        for (char e = (char)(d + 1); e <= '9'; e++) {
            CHECK(memcmp(font5x7_glyph(d), font5x7_glyph(e), 5u) != 0);
        }
    }
}

static void test_line_scale1_and_dirty(void)
{
    oled_fb_t fb;
    fb_init(&fb);
    CHECK(fb.dirty == 0xFFu);
    fb.dirty = 0u;
    CHECK(fb_line(&fb, 3u, 1u, FB_ALIGN_LEFT, "0"));
    CHECK(fb.dirty == (1u << 3));
    CHECK(memcmp(&fb.px[3][0], font5x7_glyph('0'), 5u) == 0);
    CHECK(fb.px[3][5] == 0u);                               /* gap column */
    fb.dirty = 0u;
    CHECK(fb_line(&fb, 3u, 1u, FB_ALIGN_LEFT, "0"));        /* same text */
    CHECK(fb.dirty == 0u);                                  /* nothing to send */
    CHECK(fb_line(&fb, 3u, 1u, FB_ALIGN_LEFT, ""));          /* clear */
    CHECK(fb.dirty == (1u << 3));
    for (uint32_t x = 0u; x < OLED_W; x++) {
        CHECK(fb.px[3][x] == 0u);
    }
}

static void test_line_center_and_cut(void)
{
    oled_fb_t fb;
    fb_init(&fb);
    CHECK(fb_line(&fb, 0u, 1u, FB_ALIGN_CENTER, "A"));      /* width 5 -> x = 61 */
    CHECK(fb.px[0][60] == 0u);
    CHECK(fb.px[0][61] == font5x7_glyph('A')[0]);
    CHECK(fb_line(&fb, 1u, 1u, FB_ALIGN_LEFT, "ABCDEFGHIJKLMNOPQRSTUVWXYZ"));   /* cut at 21 */
    CHECK(fb.px[1][20u * 6u] == font5x7_glyph('U')[0]);
    CHECK(fb.px[1][126] == 0u && fb.px[1][127] == 0u);
}

static void test_line_scale2(void)
{
    oled_fb_t fb;
    fb_init(&fb);
    fb.dirty = 0u;
    CHECK(fb_line(&fb, 4u, 2u, FB_ALIGN_LEFT, "I"));
    CHECK(fb.dirty == ((1u << 4) | (1u << 5)));
    /* 'I' column 2 = 0x7F (rows 0..6) -> 14 rows: page 4 = 0xFF, page 5 = 0x3F */
    CHECK(fb.px[4][4] == 0xFFu && fb.px[4][5] == 0xFFu);
    CHECK(fb.px[5][4] == 0x3Fu && fb.px[5][5] == 0x3Fu);
    /* column 1 (x = 2,3) = rows 0 and 6 -> bits 0,1 and 12,13; column 0 is empty */
    CHECK(fb.px[4][2] == 0x03u && fb.px[5][2] == 0x30u);
    CHECK(fb.px[4][0] == 0u && fb.px[5][1] == 0u);
}

static void test_bad_args(void)
{
    oled_fb_t fb;
    fb_init(&fb);
    CHECK(!fb_line(&fb, 8u, 1u, FB_ALIGN_LEFT, "X"));
    CHECK(!fb_line(&fb, 7u, 2u, FB_ALIGN_LEFT, "X"));
    CHECK(!fb_line(&fb, 0u, 3u, FB_ALIGN_LEFT, "X"));
    CHECK(!fb_line(&fb, 0u, 1u, FB_ALIGN_LEFT, NULL));
}

static void test_pin_field(void)
{
    char s[16];
    CHECK(ui_pin_field(s, sizeof s, 0u, 4u) == 7u);
    CHECK(strcmp(s, "_ _ _ _") == 0);
    CHECK(ui_pin_field(s, sizeof s, 2u, 4u) == 7u);
    CHECK(strcmp(s, "* * _ _") == 0);
    CHECK(ui_pin_field(s, sizeof s, 4u, 4u) == 7u);
    CHECK(strcmp(s, "* * * *") == 0);
    CHECK(ui_pin_field(s, sizeof s, 9u, 4u) == 7u);         /* clamped */
    CHECK(strcmp(s, "* * * *") == 0);
    CHECK(ui_pin_field(s, 7u, 1u, 4u) == 0u);               /* no room for NUL */
    CHECK(s[0] == '\0');
    CHECK(ui_pin_field(s, sizeof s, 1u, 0u) == 0u);
    /* NFR-8: never a digit, whatever the count */
    for (uint8_t e = 0u; e <= 4u; e++) {
        CHECK(ui_pin_field(s, sizeof s, e, 4u) == 7u);
        for (size_t i = 0u; s[i] != '\0'; i++) {
            CHECK(s[i] < '0' || s[i] > '9');
        }
    }
}

int main(void)
{
    RUN(test_font_table);
    RUN(test_line_scale1_and_dirty);
    RUN(test_line_center_and_cut);
    RUN(test_line_scale2);
    RUN(test_bad_args);
    RUN(test_pin_field);
    return CHECK_DONE();
}
