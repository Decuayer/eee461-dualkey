/*
 * DualKey - app_run.c
 * Origin: own.
 * Purpose: the access control application: connects events, user table, UART commands and
 *          supply monitor to app/access_fsm and applies its outputs (bolt, LEDs, buzzer,
 *          OLED, log frames).
 * Requirements: FR-3..FR-13, NFR-6 (T-19 hang), NFR-8.
 */
#include "runner.h"

#include "access_fsm.h"
#include "auth.h"
#include "buzzer.h"
#include "config.h"
#include "exti.h"
#include "leds.h"
#include "port_time.h"
#include "port_uart.h"
#include "protocol.h"
#include "protocol_codes.h"
#include "servo.h"
#include "supply_mon.h"
#include "ts_tim4.h"
#include "uart_cmd.h"
#include "ui_text.h"
#include "user_store.h"

static oled_fb_t   *s_fb;
static user_store_t s_users;
static fsm_t        s_fsm;
static bool         s_bolt_open;
static fsm_view_t   s_shown;
static bool         s_supply_low;
static uint32_t     s_supply_mv;
static uint32_t     s_active_ms;     /* last input or non-idle state, for the OLED blank */
static uint32_t     s_txovf_sent;

static size_t put(char *out, size_t k, const char *s)
{
    while (*s != '\0') {
        out[k++] = *s++;
    }
    out[k] = '\0';
    return k;
}

/* ---- FSM outputs ---------------------------------------------------------------- */

static void apply_bolt(void)
{
    const bool open = fsm_bolt_open(&s_fsm);
    if (open == s_bolt_open) {
        return;
    }
    s_bolt_open = open;
    if (open) {
        servo_unlock();
    } else {
        servo_lock();
    }
    led_green(open);
    led_red(!open);
}

static void apply(const fsm_out_t *o)
{
    apply_bolt();                              /* first: NFR-1/NFR-2 latency */
    switch (o->beep) {
    case FB_GRANT:   buzzer_play(BUZ_GRANT); break;
    case FB_DENY:    buzzer_play(BUZ_DENY);  break;
    case FB_ALARM:   buzzer_play(BUZ_ALARM); break;
    case FB_SILENCE: buzzer_stop();          break;
    case FB_NONE:
    default:         break;
    }
    for (uint8_t i = 0u; i < o->n_log; i++) {
        log_evt(o->log[i].code, o->log[i].id, o->log[i].result);
    }
}

/* Short beep for an accepted key/card, unless a result tone or the alarm is on. */
static void input_beep(const fsm_out_t *o, fsm_state_t before)
{
    if ((o->beep == FB_NONE) && (before != FS_DOOR_ALARM) && (before != FS_DENIED) &&
        (before != FS_LOCKOUT)) {
        buzzer_play(BUZ_KEY);
    }
}

/* ---- OLED ----------------------------------------------------------------------- */

static bool has_pin_field(fsm_state_t st)
{
    return (st == FS_PIN_ENTRY) || (st == FS_ADM_ADD_PIN1) || (st == FS_ADM_ADD_PIN2) ||
           (st == FS_FIRST_PIN1) || (st == FS_FIRST_PIN2);
}

static void draw(const fsm_view_t *v)
{
    char t[24];
    (void)ui_state_line(t, sizeof t, v);
    (void)fb_line(s_fb, 3u, 1u, FB_ALIGN_CENTER, t);
    t[0] = '\0';
    if (has_pin_field(v->st)) {
        (void)ui_pin_field(t, sizeof t, v->n_pin, (uint8_t)CFG_PIN_DIGITS);
    }
    (void)fb_line(s_fb, 5u, 1u, FB_ALIGN_CENTER, t);
    s_shown = *v;
}

static void draw_supply(void)
{
    char t[24] = "";
    if (s_supply_mv != 0u) {
        size_t k = put(t, 0u, s_supply_low ? "LOW 5V " : "5V ");
        (void)proto_format_volts(&t[k], sizeof t - k, s_supply_mv);
    }
    (void)fb_line(s_fb, 7u, 1u, FB_ALIGN_LEFT, t);
}

void runner_redraw(void)
{
    const fsm_view_t v = fsm_view(&s_fsm, port_time_ms());
#ifdef DUALKEY_KEYLOG
    (void)fb_line(s_fb, 0u, 2u, FB_ALIGN_CENTER, "KEYLOG");   /* never mistaken for a real build */
#else
    (void)fb_line(s_fb, 0u, 2u, FB_ALIGN_CENTER, "DUALKEY");
#endif
    draw(&v);
    draw_supply();
}

bool runner_display_on(void)
{
    return (uint32_t)(port_time_ms() - s_active_ms) < CFG_OLED_IDLE_OFF_MS;
}

#ifdef DUALKEY_KEYLOG
/* T-2 only: which key was accepted. CMake refuses this in demo and release builds. */
static void keylog(char key)
{
    char r[8] = "K";
    if (key == '*') {
        (void)put(r, 1u, "STAR");
    } else if (key == '#') {
        (void)put(r, 1u, "HASH");
    } else {
        r[1] = key;
    }
    log_evt(EVT_KEY, EVT_ID_NONE, r);
}
#endif

/* ---- inputs --------------------------------------------------------------------- */

void runner_init(oled_fb_t *fb, bool oled_ok, bool rfid_ok, uint8_t rc_ver)
{
    (void)oled_ok;
    (void)rc_ver;
    s_fb = fb;
#ifdef DUALKEY_KEYLOG
    log_text("KEYLOG TEST BUILD - key values are sent, use dummy PINs only");
#endif
    if (!rfid_ok) {
        log_text("RC522 not found");
    }
    const char *res = RES_STORE_CRC_FAIL;
    switch (us_load(&s_users)) {
    case US_LOAD_PAGE_A: res = RES_STORE_PAGE_A; break;
    case US_LOAD_PAGE_B: res = RES_STORE_PAGE_B; break;
    case US_LOAD_EMPTY:  res = RES_STORE_EMPTY;  break;
    case US_LOAD_CRC_FAIL:
    default:             break;
    }
    log_evt(EVT_STORE, EVT_ID_NONE, res);
    s_active_ms = port_time_ms();
    fsm_init(&s_fsm, &s_users, exti_door_is_open(), s_active_ms);
    runner_redraw();
}

static void uart_line(uint32_t now)
{
    char line[PROTO_MAX_LINE];
    char reply[PROTO_MAX_LINE];
    size_t len = 0u;
    bool too_long = false;
    if (!port_uart_take_line(line, sizeof line, &len, &too_long)) {
        return;
    }
    ucmd_result_t r;
    const size_t n = ucmd_handle(line, len, too_long, fsm_in_admin_menu(&s_fsm), &s_users,
                                 s_fsm.entropy, reply, sizeof reply, &r);
    auth_wipe(line, sizeof line);              /* NFR-8: $CMD,ADD carries a PIN */
    (void)port_uart_write(reply, n);
    if (r.action != UCMD_NONE) {
        fsm_admin_activity(&s_fsm, now);
    }
    if ((r.action == UCMD_ENROLLED) || (r.action == UCMD_DELETED)) {
        char id[8];
        (void)proto_format_user(id, sizeof id, r.idx);
        log_evt((r.action == UCMD_ENROLLED) ? EVT_ENROL : EVT_DELETE, id, RES_OK);
    }
    if (r.action == UCMD_HANG) {
        for (;;) {
            /* T-19: the reply still leaves by interrupt, the IWDG is no longer fed */
        }
    }
}

void runner_event(const event_t *ev)
{
    const uint32_t now = port_time_ms();
    const fsm_state_t before = s_fsm.st;
    fsm_out_t o;
    s_active_ms = now;
    fsm_mix_entropy(&s_fsm, ts_now_us());      /* human timing: salt of the next user */
    switch ((event_type_t)ev->type) {
    case EV_EXIT:
        fsm_exit(&s_fsm, now, &o);
        apply(&o);
        break;
    case EV_KEY:
#ifdef DUALKEY_KEYLOG
        keylog((char)ev->arg);
#endif
        fsm_key(&s_fsm, (char)ev->arg, now, &o);
        apply(&o);
        input_beep(&o, before);
        break;
    case EV_DOOR:
        log_evt(EVT_DOOR, EVT_ID_NONE, (ev->arg != 0u) ? RES_OPEN : RES_CLOSED);
        fsm_door(&s_fsm, ev->arg != 0u, now, &o);
        apply(&o);
        break;
    case EV_UART_LINE:
        uart_line(now);
        break;
    default:
        break;
    }
}

void runner_card(const picc_uid_t *uid, uint32_t read_us)
{
    const uint32_t now = port_time_ms();
    const fsm_state_t before = s_fsm.st;
    fsm_out_t o;
    (void)read_us;
    s_active_ms = now;
    fsm_mix_entropy(&s_fsm, ts_now_us());
    fsm_card(&s_fsm, uid->b, uid->len, now, &o);
    apply(&o);
    if (s_fsm.st != before) {
        input_beep(&o, before);                /* silent if the card was ignored */
    }
}

void runner_supply(uint32_t mv)
{
    char v[12];
    s_supply_mv = mv;
    (void)proto_format_volts(v, sizeof v, mv);
    switch (supply_update(&s_supply_low, mv)) {
    case SUPPLY_WENT_LOW:  log_evt(EVT_VLOW, EVT_ID_NONE, v); break;
    case SUPPLY_RECOVERED: log_evt(EVT_VOK, EVT_ID_NONE, v);  break;
    case SUPPLY_NO_CHANGE:
    default:               break;
    }
    draw_supply();
}

static void report_tx_overflow(void)
{
    const uint32_t n = port_uart_tx_dropped();
    if (n == s_txovf_sent) {
        return;
    }
    char frame[PROTO_MAX_LINE];
    char res[16];
    const size_t k = put(res, 0u, RES_DROP_PREFIX);
    (void)proto_format_u32(&res[k], sizeof res - k, n);
    const size_t len = proto_build_evt(frame, sizeof frame, port_time_ms(), EVT_TXOVF,
                                       EVT_ID_NONE, res);
    if (port_uart_tx_free() > 0u) {            /* a failed push would count as a drop */
        (void)port_uart_write(frame, len);
        s_txovf_sent = n;
    }
}

void runner_poll(void)
{
    const uint32_t now = port_time_ms();
    fsm_out_t o;
    fsm_tick(&s_fsm, now, &o);
    apply(&o);
    if (s_fsm.st != FS_IDLE) {
        s_active_ms = now;
    }
    const fsm_view_t v = fsm_view(&s_fsm, now);
    if ((v.st != s_shown.st) || (v.n_pin != s_shown.n_pin) || (v.del_val != s_shown.del_val) ||
        (v.secs_left != s_shown.secs_left)) {
        draw(&v);
    }
    report_tx_overflow();
}
