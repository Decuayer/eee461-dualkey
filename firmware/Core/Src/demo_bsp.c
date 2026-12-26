/*
 * DualKey - demo_bsp.c
 * Origin: own.
 * Purpose: bring-up behaviour for the Step B/C checklists (presets hw-demo / sim-demo):
 *          exit button -> unlock, relock after 5 s; keys beep and step the masked field;
 *          cards are shown; TEXT lines for the bench. No access control in this build.
 * Requirements: T-1, T-2 (partial), T-8, T-14 bring-up; NFR-8 (key values never printed).
 */
#include "runner.h"

#include "buzzer.h"
#include "config.h"
#include "leds.h"
#include "port_crc32.h"
#include "port_time.h"
#include "protocol.h"
#include "protocol_codes.h"
#include "servo.h"
#include "ui_text.h"

static oled_fb_t *s_fb;
static bool     s_unlocked;
static uint32_t s_relock_at_ms;
static uint32_t s_supply_mv;
static bool     s_supply_seen;
static uint8_t  s_pin_n;             /* COUNT of digits typed, never the digits */
static char     s_status[16] = "READY";

static size_t put(char *out, size_t k, const char *s)
{
    while (*s != '\0') {
        out[k++] = *s++;
    }
    out[k] = '\0';
    return k;
}

void runner_redraw(void)
{
    char t[24];
    (void)fb_line(s_fb, 0u, 2u, FB_ALIGN_CENTER, "DUALKEY");
    (void)fb_line(s_fb, 3u, 1u, FB_ALIGN_CENTER, s_status);
    (void)ui_pin_field(t, sizeof t, s_pin_n, (uint8_t)CFG_PIN_DIGITS);
    (void)fb_line(s_fb, 5u, 1u, FB_ALIGN_CENTER, t);
    if (s_supply_seen) {
        const size_t k = put(t, 0u, "5V ");
        (void)proto_format_volts(&t[k], sizeof t - k, s_supply_mv);
        (void)fb_line(s_fb, 7u, 1u, FB_ALIGN_LEFT, t);
    }
}

void runner_init(oled_fb_t *fb, bool oled_ok, bool rfid_ok, uint8_t rc_ver)
{
    static const char hex[] = "0123456789ABCDEF";
    s_fb = fb;
    if (rfid_ok) {
        char t[] = "RC522 version 0x??";
        t[16] = hex[rc_ver >> 4];
        t[17] = hex[rc_ver & 0x0Fu];
        log_text(t);
    } else {
        log_text("RC522 not found");
    }
    if (!oled_ok) {
        log_text("OLED not found");
    }
    /* CRC unit self-test against the host reference vector */
    static const uint32_t w = 0x12345678u;
    log_text((port_crc32_words(&w, 1u) == 0xDF8A8A2Bu) ? "CRC unit OK" : "CRC unit FAIL");
    runner_redraw();
}

void runner_event(const event_t *ev)
{
    switch ((event_type_t)ev->type) {
    case EV_EXIT:
        servo_unlock();
        led_red(false);
        led_green(true);
        buzzer_play(BUZ_GRANT);
        s_unlocked = true;
        s_relock_at_ms = port_time_ms() + CFG_RELOCK_MS;
        log_evt(EVT_EXIT, EVT_ID_NONE, RES_OK);
        break;
    case EV_KEY:
        buzzer_play(BUZ_KEY);
        log_text("KEY");                       /* that a key came, never which (NFR-8) */
        if ((ev->arg == (uint8_t)'*') || (ev->arg == (uint8_t)'#')) {
            s_pin_n = 0u;
        } else if ((ev->arg >= (uint8_t)'0') && (ev->arg <= (uint8_t)'9')) {
            s_pin_n = (s_pin_n >= CFG_PIN_DIGITS) ? 1u : (uint8_t)(s_pin_n + 1u);
        } else {
            /* A..D: admin keys, ignored in bring-up */
        }
        runner_redraw();
        break;
    case EV_DOOR:
        log_evt(EVT_DOOR, EVT_ID_NONE, (ev->arg != 0u) ? RES_OPEN : RES_CLOSED);
        break;
    default:
        break;
    }
}

void runner_card(const picc_uid_t *uid, uint32_t read_us)
{
    char t[64];
    buzzer_play(BUZ_KEY);
    size_t k = put(s_status, 0u, "CARD ");
    (void)proto_format_uid2(&s_status[k], sizeof s_status - k, uid->b, uid->len);
    runner_redraw();
    k = put(t, 0u, s_status);                  /* TEXT line for T-1 bring-up */
    k = put(t, k, " len=");
    k += proto_format_u32(&t[k], sizeof t - k, uid->len);
    k = put(t, k, " read_us=");
    (void)proto_format_u32(&t[k], sizeof t - k, read_us);
    log_text(t);
}

void runner_supply(uint32_t mv)
{
    char t[24];
    s_supply_mv = mv;
    s_supply_seen = true;
    const size_t k = put(t, 0u, "5V ");
    (void)proto_format_volts(&t[k], sizeof t - k, mv);
    log_text(t);
    runner_redraw();
}

void runner_poll(void)
{
    if (s_unlocked && ((int32_t)(port_time_ms() - s_relock_at_ms) >= 0)) {
        s_unlocked = false;
        servo_lock();
        led_green(false);
        led_red(true);
        log_evt(EVT_RELOCK, EVT_ID_NONE, RES_OK);
    }
}

bool runner_display_on(void)
{
    return true;
}
