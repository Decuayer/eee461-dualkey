/*
 * DualKey - test_app_run.c
 * Origin: own.
 * Purpose: end-to-end host test of Core/Src/app_run.c with the real FSM, user store, UART
 *          command and OLED code; only drivers and time are faked. Same flows as the Wokwi
 *          scenarios sim/scenarios/step-d-*.yaml.
 * Requirements: FR-3, FR-4, FR-5, FR-6, FR-8, FR-9, FR-11, FR-12, FR-13, NFR-8.
 */
#include <stdio.h>
#include <string.h>

#include "check.h"
#include "config.h"
#include "exti.h"
#include "fake_flash.h"
#include "leds.h"
#include "port_time.h"
#include "port_uart.h"
#include "protocol.h"
#include "runner.h"
#include "servo.h"
#include "ts_tim4.h"

/* ---- fakes ---------------------------------------------------------------------- */

static uint32_t s_now;
static bool s_bolt, s_red, s_green, s_door;
static char s_log[16384];            /* everything the board sent */
static size_t s_log_n;
static char s_rx[PROTO_MAX_LINE];
static bool s_rx_full;
static uint32_t s_dropped;
static uint32_t s_free = 16u;
static oled_fb_t s_fb;

uint32_t port_time_ms(void) { return s_now; }
uint32_t ts_now_us(void) { return s_now * 1000u + 137u; }
void servo_lock(void) { s_bolt = false; }
void servo_unlock(void) { s_bolt = true; }
void led_red(bool on) { s_red = on; }
void led_green(bool on) { s_green = on; }
bool exti_door_is_open(void) { return s_door; }
uint32_t port_uart_tx_dropped(void) { return s_dropped; }
uint32_t port_uart_tx_free(void) { return s_free; }

bool port_uart_write(const char *data, size_t len)
{
    CHECK((len > 0u) && (s_log_n + len < sizeof s_log));
    memcpy(&s_log[s_log_n], data, len);
    s_log_n += len;
    s_log[s_log_n] = '\0';
    return true;
}

bool port_uart_take_line(char *out, size_t cap, size_t *len, bool *too_long)
{
    if (!s_rx_full) {
        return false;
    }
    s_rx_full = false;
    *len = strlen(s_rx);
    *too_long = false;
    CHECK(*len < cap);
    memcpy(out, s_rx, *len + 1u);
    return true;
}

void log_evt(const char *code, const char *id, const char *result)
{
    char f[PROTO_MAX_LINE];
    const size_t n = proto_build_evt(f, sizeof f, s_now, code, id, result);
    CHECK(n > 0u);
    (void)port_uart_write(f, n);
}

void log_text(const char *line)
{
    (void)port_uart_write(line, strlen(line));
}

/* ---- board actions -------------------------------------------------------------- */

static const uint8_t BLUE[4] = { 0x9Au, 0x3Fu, 0x01u, 0x02u };
static const uint8_t GREEN[4] = { 0x11u, 0x22u, 0x33u, 0x44u };
static const uint8_t RED[4] = { 0xAAu, 0xBBu, 0xCCu, 0xDDu };

static void run_ms(uint32_t ms)
{
    for (uint32_t i = 0u; i < ms; i += 10u) {
        s_now += 10u;
        runner_poll();
    }
}

static void ev(event_type_t type, uint8_t arg)
{
    const event_t e = { (uint8_t)type, arg, 0u, s_now };
    runner_event(&e);
    runner_poll();
}

static void keys(const char *k)
{
    for (; *k != '\0'; k++) {
        ev(EV_KEY, (uint8_t)*k);
        run_ms(120u);
    }
}

static void tap(const uint8_t uid[4])
{
    picc_uid_t u;
    memset(&u, 0, sizeof u);
    memcpy(u.b, uid, 4u);
    u.len = 4u;
    runner_card(&u, 4000u);
    run_ms(400u);
}

static void door(bool open)
{
    s_door = open;
    ev(EV_DOOR, open ? 1u : 0u);
}

static void cmd(const char *body)
{
    static const char hex[] = "0123456789ABCDEF";
    const size_t n = strlen(body);
    const uint8_t c = proto_crc8((const uint8_t *)body, n, 0u);
    s_rx[0] = '$';
    memcpy(&s_rx[1], body, n);
    s_rx[n + 1u] = '*';
    s_rx[n + 2u] = hex[c >> 4];
    s_rx[n + 3u] = hex[c & 0x0Fu];
    s_rx[n + 4u] = '\0';
    s_rx_full = true;
    ev(EV_UART_LINE, 0u);
}

/* True if text was sent since the last sent()/mark(); consumes the log. */
static size_t s_seen;
static void mark(void) { s_seen = s_log_n; }
static bool sent(const char *text)
{
    const char *p = strstr(&s_log[s_seen], text);
    if (p == NULL) {
        return false;
    }
    s_seen = (size_t)(p - s_log) + strlen(text);
    return true;
}

static bool is_locked(void) { return !s_bolt && s_red && !s_green; }
static bool is_open(void) { return s_bolt && !s_red && s_green; }

static void boot(void)
{
    s_now += 1000u;
    s_bolt = false;                  /* main.c: servo_init_locked(), red LED on */
    s_red = true;
    s_green = false;
    runner_init(&s_fb, true, true, 0x92u);
    run_ms(100u);
}

static void fresh_board_with_master(void)
{
    fake_flash_reset();
    s_door = false;
    mark();
    boot();
    CHECK(sent(",STORE,-,EMPTY*"));
    tap(BLUE);
    keys("1111#1111#");
    CHECK(sent(",ENROL,U00,OK*"));
    CHECK(is_locked());
}

/* ---- flows ---------------------------------------------------------------------- */

static void test_access(void)
{
    fresh_board_with_master();
    tap(BLUE);
    keys("1111#");
    CHECK(sent(",ADMIN,U00,ENTER*"));
    CHECK(is_locked());                              /* master card opens the menu only */
    keys("A");
    tap(GREEN);
    keys("2580#2580#");
    CHECK(sent(",ENROL,U01,OK*") && sent(",ADMIN,U00,EXIT*"));

    tap(GREEN);
    keys("258");
    CHECK(is_locked());
    ev(EV_KEY, (uint8_t)'0');
    ev(EV_KEY, (uint8_t)'#');
    const uint32_t t0 = s_now;
    CHECK(sent(",GRANT,U01,OK*") && is_open());
    while (is_open() && (s_now - t0 < 20000u)) {
        run_ms(10u);
    }
    CHECK(s_now - t0 == CFG_RELOCK_MS);
    CHECK(sent(",RELOCK,-,OK*") && is_locked());

    tap(GREEN);
    keys("2581#");
    CHECK(sent(",DENY,U01,BAD_PIN*") && is_locked());
    run_ms(CFG_DENIED_MS);
    tap(RED);
    CHECK(sent(",DENY,UID:AABB,UNKNOWN_CARD*") && is_locked());
    run_ms(CFG_DENIED_MS);
    tap(GREEN);
    keys("25*");
    CHECK(sent(",DENY,U01,CANCEL*"));
    tap(GREEN);
    keys("25");
    run_ms(CFG_PIN_TIMEOUT_MS - 200u);
    CHECK(!sent(",DENY,U01,TIMEOUT*"));
    run_ms(200u);
    CHECK(sent(",DENY,U01,TIMEOUT*") && is_locked());

    /* power cycle: both users survive in flash (FR-8) */
    boot();
    CHECK(sent(",STORE,-,PAGE_"));
    CHECK(is_locked());
    tap(GREEN);
    keys("2580#");
    CHECK(sent(",GRANT,U01,OK*") && is_open());
    run_ms(CFG_RELOCK_MS);
    CHECK(sent(",RELOCK,-,OK*"));

    tap(BLUE);
    keys("1111#B1#");
    CHECK(sent(",DELETE,U01,OK*") && sent(",ADMIN,U00,EXIT*"));
    tap(GREEN);
    CHECK(sent(",DENY,UID:1122,UNKNOWN_CARD*") && is_locked());
}

static void three_wrong(void)
{
    for (int i = 0; i < 3; i++) {
        tap(BLUE);
        keys("1234#");
        CHECK(sent(",DENY,U00,BAD_PIN*"));
        if (i < 2) {
            run_ms(CFG_DENIED_MS);
        }
    }
    CHECK(sent(",LOCKOUT,U00,START*"));
}

static void test_lockout(void)
{
    fresh_board_with_master();
    three_wrong();
    mark();
    tap(BLUE);
    keys("1111#");
    CHECK(s_seen == s_log_n);                        /* right PIN: no frame at all */
    CHECK(is_locked());
    run_ms(CFG_LOCKOUT_MS);
    CHECK(sent(",LOCKOUT,U00,END*"));
    tap(BLUE);
    keys("1111#");
    CHECK(sent(",ADMIN,U00,ENTER*"));
    keys("*");
    CHECK(sent(",ADMIN,U00,EXIT*"));
    three_wrong();
    ev(EV_EXIT, 0u);                                 /* FR-11: every state */
    CHECK(sent(",LOCKOUT,U00,END*") && sent(",EXIT,-,OK*") && is_open());
    run_ms(CFG_RELOCK_MS);
    CHECK(is_locked());
}

static void test_uart_and_door(void)
{
    fresh_board_with_master();
    cmd("CMD,LIST");
    CHECK(sent("$NAK,NOT_ADMIN*"));
    cmd("CMD,ADD,11223344,2580");
    CHECK(sent("$NAK,NOT_ADMIN*"));
    tap(BLUE);
    keys("1111#");
    cmd("CMD,LIST");
    CHECK(sent("$ACK,LIST,1,U00*"));
    cmd("CMD,ADD,11223344,2580");
    CHECK(sent("$ACK,ADD,U01*") && sent(",ENROL,U01,OK*"));
    cmd("CMD,ADD,11223344,2580");
    CHECK(sent("$NAK,DUP*"));
    cmd("CMD,DEL,0");
    CHECK(sent("$NAK,MASTER*"));
    run_ms(CFG_ADMIN_TIMEOUT_MS - 1000u);
    cmd("CMD,LIST");                                 /* a command restarts the 30 s */
    CHECK(sent("$ACK,LIST,2,U00,U01*"));
    run_ms(CFG_ADMIN_TIMEOUT_MS - 1000u);
    CHECK(!sent(",ADMIN,U00,TIMEOUT*"));
    keys("*");

    tap(GREEN);
    keys("2580#");
    CHECK(sent(",GRANT,U01,OK*"));
    door(true);
    CHECK(sent(",DOOR,-,OPEN*"));
    run_ms(CFG_DOOR_ALARM_MS - 10u);
    CHECK(!sent(",ALARM,-,DOOR_OPEN*") && is_open());
    run_ms(10u);
    CHECK(sent(",ALARM,-,DOOR_OPEN*") && is_open());
    door(false);
    CHECK(sent(",DOOR,-,CLOSED*") && sent(",ALARM,-,CLEAR*") && sent(",RELOCK,-,OK*"));
    CHECK(is_locked());
}

static void test_supply_overflow_and_blank(void)
{
    mark();
    runner_supply(5000u);
    runner_supply(4420u);
    CHECK(sent(",VLOW,-,4.42V*"));
    runner_supply(4550u);
    CHECK(!sent(",VOK,"));
    runner_supply(4610u);
    CHECK(sent(",VOK,-,4.61V*"));

    s_dropped = 7u;
    s_free = 0u;
    run_ms(50u);
    CHECK(!sent(",TXOVF,"));                         /* queue full: would be lost too */
    s_free = 3u;
    run_ms(50u);
    CHECK(sent(",TXOVF,-,DROP:7*"));
    run_ms(50u);
    CHECK(!sent(",TXOVF,"));                         /* reported once */

    ev(EV_KEY, (uint8_t)'5');
    CHECK(runner_display_on());
    run_ms(CFG_OLED_IDLE_OFF_MS - 20u);
    CHECK(runner_display_on());
    run_ms(20u);
    CHECK(!runner_display_on());
    ev(EV_KEY, (uint8_t)'5');
    CHECK(runner_display_on());
}

/* T-21 on the whole output of all flows above: no PIN anywhere. */
static void test_no_pin_in_log(void)
{
    static const char *const pins[] = { "1111", "2580", "2581", "1234" };
    for (size_t i = 0u; i < sizeof pins / sizeof pins[0]; i++) {
        for (const char *p = s_log; (p = strstr(p, pins[i])) != NULL; p++) {
            /* allowed only in the time stamp "$EVT,<t_ms>," (by chance) */
            const char *d = p;
            while ((d > s_log) && (d[-1] >= '0') && (d[-1] <= '9')) {
                d--;
            }
            const bool in_time = (d >= &s_log[5]) && (memcmp(d - 5, "$EVT,", 5u) == 0);
            if (!in_time) {
                fprintf(stderr, "PIN-like text: %.40s\n", d);
            }
            CHECK(in_time);
        }
    }
    CHECK(s_log_n > 1000u);
}

int main(void)
{
    RUN(test_access);
    RUN(test_lockout);
    RUN(test_uart_and_door);
    RUN(test_supply_overflow_and_blank);
    RUN(test_no_pin_in_log);
    return CHECK_DONE();
}
