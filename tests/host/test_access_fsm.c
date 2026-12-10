/*
 * DualKey - test_access_fsm.c
 * Origin: own.
 * Purpose: host tests for app/access_fsm: every transition of proposal Fig. 3, all
 *          timeouts at their exact limit, first-master and admin enrolment, exit button
 *          from every state, PIN buffer wiped after use.
 * Requirements: FR-3, FR-4, FR-5, FR-9, FR-11, FR-12, NFR-8; T-4..T-6, T-10, T-12, T-13.
 */
#include <string.h>

#include "access_fsm.h"
#include "auth.h"
#include "check.h"
#include "fake_flash.h"
#include "ui_text.h"

static const uint8_t MASTER[4] = { 0x9Au, 0x3Fu, 0x01u, 0x02u };
static const uint8_t USER[4] = { 0x11u, 0x22u, 0x33u, 0x44u };
static const uint8_t OTHER[7] = { 0x04u, 0x11u, 0x22u, 0x33u, 0x44u, 0x55u, 0x66u };

static user_store_t s_us;
static fsm_t s_f;
static fsm_out_t s_o;
static uint32_t s_t;

static void enrol(const uint8_t *uid, uint8_t len, const char *pin, bool master)
{
    uint8_t idx = 0u;
    const uint16_t salt = auth_make_salt(uid[0]);
    CHECK(us_add(&s_us, uid, len, auth_pin_hash(pin, 4u, salt), salt, master, &idx) == US_OK);
}

/* U00 master 9A3F0102 / 1111, U01 user 11223344 / 2580 */
static void fresh(uint32_t t0)
{
    fake_flash_reset();
    (void)us_load(&s_us);
    enrol(MASTER, 4u, "1111", true);
    enrol(USER, 4u, "2580", false);
    s_t = t0;
    fsm_init(&s_f, &s_us, false, s_t);
    CHECK(s_f.st == FS_IDLE && !fsm_bolt_open(&s_f));
}

static void card(const uint8_t *uid, uint8_t len) { fsm_card(&s_f, uid, len, s_t, &s_o); }

static void keys(const char *s)
{
    for (; *s != '\0'; s++) {
        s_t += 50u;
        fsm_key(&s_f, *s, s_t, &s_o);
    }
}

static void tick_after(uint32_t ms)
{
    s_t += ms;
    fsm_tick(&s_f, s_t, &s_o);
}

static bool logged(unsigned i, const char *code, const char *id, const char *res)
{
    return (i < s_o.n_log) && (strcmp(s_o.log[i].code, code) == 0) &&
           (strcmp(s_o.log[i].id, id) == 0) && (strcmp(s_o.log[i].result, res) == 0);
}

static bool pin_wiped(void)
{
    static const char zero[CFG_PIN_DIGITS] = { 0 };
    return (memcmp(s_f.pin, zero, sizeof zero) == 0) && (s_f.n_pin == 0u);
}

static void wrong_pin(void)
{
    card(USER, 4u);
    CHECK(s_f.st == FS_PIN_ENTRY);
    keys("0000#");
}

static void to_admin(void)
{
    card(MASTER, 4u);
    keys("1111#");
    CHECK(s_f.st == FS_ADMIN);
}

static void test_grant_and_relock(void)
{
    fresh(1000u);
    card(USER, 4u);
    CHECK(s_f.st == FS_PIN_ENTRY && s_o.n_log == 0u);
    keys("2580");
    CHECK(fsm_view(&s_f, s_t).n_pin == 4u && s_f.st == FS_PIN_ENTRY);
    keys("9");                                          /* 5th digit ignored */
    keys("#");
    CHECK(s_f.st == FS_UNLOCKED && fsm_bolt_open(&s_f) && s_o.beep == FB_GRANT);
    CHECK(s_o.n_log == 1u && logged(0u, "GRANT", "U01", "OK"));
    CHECK(pin_wiped());
    /* door never opened: relock 5 s after the unlock */
    tick_after(4999u);
    CHECK(s_f.st == FS_UNLOCKED);
    tick_after(1u);
    CHECK(s_f.st == FS_IDLE && !fsm_bolt_open(&s_f) && logged(0u, "RELOCK", "-", "OK"));
}

static void test_relock_after_door(void)
{
    fresh(0u);
    card(USER, 4u);
    keys("2580#");
    s_t += 1000u;
    fsm_door(&s_f, true, s_t, &s_o);
    tick_after(8000u);
    CHECK(s_f.st == FS_UNLOCKED);                        /* open door never relocks */
    fsm_door(&s_f, false, s_t, &s_o);
    tick_after(4999u);
    CHECK(s_f.st == FS_UNLOCKED);
    tick_after(1u);
    CHECK(s_f.st == FS_IDLE && logged(0u, "RELOCK", "-", "OK"));
}

static void test_door_alarm(void)
{
    fresh(0u);
    card(USER, 4u);
    keys("2580#");
    fsm_door(&s_f, true, s_t, &s_o);
    tick_after(14999u);
    CHECK(s_f.st == FS_UNLOCKED);
    tick_after(1u);
    CHECK(s_f.st == FS_DOOR_ALARM && s_o.beep == FB_ALARM && logged(0u, "ALARM", "-", "DOOR_OPEN"));
    CHECK(fsm_bolt_open(&s_f));                          /* never lock against an open door */
    fsm_door(&s_f, false, s_t, &s_o);
    CHECK(s_f.st == FS_IDLE && s_o.beep == FB_SILENCE);
    CHECK(logged(0u, "ALARM", "-", "CLEAR") && logged(1u, "RELOCK", "-", "OK"));
}

static void test_unlock_with_open_door(void)
{
    fresh(0u);
    fsm_door(&s_f, true, s_t, &s_o);                     /* opened while idle */
    tick_after(60000u);
    CHECK(s_f.st == FS_IDLE && s_o.n_log == 0u);
    fsm_exit(&s_f, s_t, &s_o);
    tick_after(14999u);                                  /* 15 s count from the unlock */
    CHECK(s_f.st == FS_UNLOCKED);                        /* and no relock at 5 s */
    tick_after(1u);
    CHECK(s_f.st == FS_DOOR_ALARM);
}

static void test_denied_cancel_timeout(void)
{
    fresh(0u);
    card(OTHER, 7u);
    CHECK(s_f.st == FS_DENIED && s_o.beep == FB_DENY && logged(0u, "DENY", "UID:0411", "UNKNOWN_CARD"));
    card(USER, 4u);                                      /* ignored while DENIED */
    CHECK(s_f.st == FS_DENIED);
    tick_after(1999u);
    CHECK(s_f.st == FS_DENIED);
    tick_after(1u);
    CHECK(s_f.st == FS_IDLE);
    CHECK(s_f.fails == 0u);                              /* unknown cards do not count */

    card(USER, 4u);
    keys("25*");
    CHECK(s_f.st == FS_IDLE && logged(0u, "DENY", "U01", "CANCEL") && pin_wiped());

    card(USER, 4u);
    tick_after(9000u);
    keys("2");                                           /* a key restarts the 10 s */
    tick_after(9999u);
    CHECK(s_f.st == FS_PIN_ENTRY);
    tick_after(1u);
    CHECK(s_f.st == FS_IDLE && logged(0u, "DENY", "U01", "TIMEOUT") && pin_wiped());
}

static void test_lockout(void)
{
    fresh(0u);
    wrong_pin();
    CHECK(s_f.st == FS_DENIED && logged(0u, "DENY", "U01", "BAD_PIN") && s_o.n_log == 1u);
    tick_after(2000u);
    card(USER, 4u);
    keys("12#");                                         /* too short = wrong PIN */
    CHECK(s_f.st == FS_DENIED);
    tick_after(2000u);
    wrong_pin();
    CHECK(s_f.st == FS_LOCKOUT && logged(0u, "DENY", "U01", "BAD_PIN") &&
          logged(1u, "LOCKOUT", "U01", "START"));
    CHECK(fsm_view(&s_f, s_t).secs_left == 30u);
    card(USER, 4u);
    keys("2580#");
    CHECK(s_f.st == FS_LOCKOUT);                         /* correct PIN ignored */
    const uint32_t start = s_f.t_enter;
    s_t = start + 29999u;
    fsm_tick(&s_f, s_t, &s_o);
    CHECK(s_f.st == FS_LOCKOUT && fsm_view(&s_f, s_t).secs_left == 1u);
    tick_after(1u);
    CHECK(s_f.st == FS_IDLE && logged(0u, "LOCKOUT", "U01", "END") && s_f.fails == 0u);
    /* n := 0 after the lockout: two more wrong PINs do not lock again */
    wrong_pin();
    tick_after(2000u);
    wrong_pin();
    CHECK(s_f.st == FS_DENIED);
    tick_after(2000u);
    card(USER, 4u);
    keys("2580#");
    CHECK(s_f.st == FS_UNLOCKED && s_f.fails == 0u);     /* a grant resets n */
}

static void test_admin_add(void)
{
    fresh(0u);
    card(MASTER, 4u);
    keys("1111#");
    CHECK(s_f.st == FS_ADMIN && logged(0u, "ADMIN", "U00", "ENTER") && !fsm_bolt_open(&s_f));
    CHECK(fsm_in_admin_menu(&s_f));
    keys("A");
    CHECK(s_f.st == FS_ADM_ADD_CARD);
    card(USER, 4u);
    CHECK(s_f.st == FS_ADM_ADD_CARD && s_o.beep == FB_DENY);     /* already enrolled */
    card(OTHER, 7u);
    CHECK(s_f.st == FS_ADM_ADD_PIN1);
    keys("13#");
    CHECK(s_f.st == FS_ADM_ADD_PIN1 && s_o.beep == FB_DENY && pin_wiped());
    keys("1357#");
    CHECK(s_f.st == FS_ADM_ADD_PIN2 && pin_wiped());
    keys("1358#");                                       /* repeat differs */
    CHECK(s_f.st == FS_ADM_ADD_PIN1 && s_o.beep == FB_DENY && us_count(&s_us) == 2u);
    keys("1357#1357#");
    CHECK(s_f.st == FS_IDLE && s_o.beep == FB_GRANT && us_count(&s_us) == 3u);
    CHECK(logged(0u, "ENROL", "U02", "OK") && logged(1u, "ADMIN", "U00", "EXIT"));
    CHECK(!us_is_master(&s_us, 2u) && pin_wiped() && s_f.pin1_hash == 0u);
    card(OTHER, 7u);                                     /* the new user can enter */
    keys("1357#");
    CHECK(s_f.st == FS_UNLOCKED && logged(0u, "GRANT", "U02", "OK"));
}

static void test_admin_delete(void)
{
    fresh(0u);
    to_admin();
    keys("B0#");
    CHECK(s_f.st == FS_ADM_DEL && s_o.beep == FB_DENY && us_used(&s_us, 0u));   /* master */
    keys("7#");
    CHECK(s_f.st == FS_ADM_DEL && s_o.beep == FB_DENY);                         /* empty slot */
    keys("99#");
    CHECK(s_f.st == FS_ADM_DEL && s_o.beep == FB_DENY);                         /* range */
    keys("#");
    CHECK(s_f.st == FS_ADM_DEL && s_o.beep == FB_DENY);                         /* nothing typed */
    keys("01");
    CHECK(fsm_view(&s_f, s_t).del_val == 1u);
    keys("#");
    CHECK(s_f.st == FS_IDLE && logged(0u, "DELETE", "U01", "OK") && logged(1u, "ADMIN", "U00", "EXIT"));
    card(USER, 4u);
    CHECK(s_f.st == FS_DENIED && logged(0u, "DENY", "UID:1122", "UNKNOWN_CARD"));
}

static void test_admin_leave_and_timeout(void)
{
    fresh(0u);
    to_admin();
    keys("A*");
    CHECK(s_f.st == FS_ADMIN);                           /* '*' leaves the sub-step */
    keys("*");
    CHECK(s_f.st == FS_IDLE && logged(0u, "ADMIN", "U00", "EXIT"));
    to_admin();
    tick_after(29000u);
    fsm_admin_activity(&s_f, s_t);                       /* UART command restarts 30 s */
    tick_after(29999u);
    CHECK(s_f.st == FS_ADMIN);
    tick_after(1u);
    CHECK(s_f.st == FS_IDLE && logged(0u, "ADMIN", "U00", "TIMEOUT"));
    to_admin();
    keys("A");
    card(OTHER, 7u);
    keys("12");
    tick_after(30000u);
    CHECK(s_f.st == FS_IDLE && logged(0u, "ADMIN", "U00", "TIMEOUT") && pin_wiped());
}

static void test_admin_flash_error(void)
{
    fresh(0u);
    to_admin();
    keys("A");
    card(OTHER, 7u);
    keys("1357#");
    g_flash_cut_after_hw = 3;
    keys("1357#");
    CHECK(s_f.st == FS_ADMIN && s_o.beep == FB_DENY && s_o.n_log == 0u && us_count(&s_us) == 2u);
    g_flash_cut_after_hw = -1;
}

static void test_first_master(void)
{
    fake_flash_reset();
    (void)us_load(&s_us);
    s_t = 0u;
    fsm_init(&s_f, &s_us, false, 0u);
    card(MASTER, 4u);
    CHECK(s_f.st == FS_FIRST_PIN1);
    keys("1111#1112#");
    CHECK(s_f.st == FS_FIRST_PIN1 && s_o.beep == FB_DENY && us_count(&s_us) == 0u);
    keys("1111#1111#");
    CHECK(s_f.st == FS_IDLE && logged(0u, "ENROL", "U00", "OK") && us_is_master(&s_us, 0u));
    /* the window is closed: the next unknown card is refused */
    card(OTHER, 7u);
    CHECK(s_f.st == FS_DENIED && logged(0u, "DENY", "UID:0411", "UNKNOWN_CARD"));
    tick_after(2000u);
    to_admin();

    fake_flash_reset();
    (void)us_load(&s_us);
    fsm_init(&s_f, &s_us, false, s_t);
    card(MASTER, 4u);
    keys("*");
    CHECK(s_f.st == FS_IDLE && logged(0u, "DENY", "UID:9A3F", "CANCEL") && us_count(&s_us) == 0u);
    card(MASTER, 4u);
    keys("1111#");
    tick_after(10000u);
    CHECK(s_f.st == FS_IDLE && logged(0u, "DENY", "UID:9A3F", "TIMEOUT") && us_count(&s_us) == 0u);
}

/* Bring a fresh FSM into state st. */
static void goto_state(fsm_state_t st)
{
    fresh(500u);
    switch (st) {
    case FS_PIN_ENTRY: card(USER, 4u); keys("25"); break;
    case FS_DENIED: wrong_pin(); break;
    case FS_LOCKOUT:
        for (int i = 0; i < 3; i++) {
            wrong_pin();
            if (i < 2) {
                tick_after(2000u);
            }
        }
        break;
    case FS_UNLOCKED: card(USER, 4u); keys("2580#"); break;
    case FS_DOOR_ALARM:
        card(USER, 4u);
        keys("2580#");
        fsm_door(&s_f, true, s_t, &s_o);
        tick_after(15000u);
        break;
    case FS_ADMIN: to_admin(); break;
    case FS_ADM_ADD_CARD: to_admin(); keys("A"); break;
    case FS_ADM_ADD_PIN1: to_admin(); keys("A"); card(OTHER, 7u); keys("1"); break;
    case FS_ADM_ADD_PIN2: to_admin(); keys("A"); card(OTHER, 7u); keys("1357#1"); break;
    case FS_ADM_DEL: to_admin(); keys("B1"); break;
    case FS_FIRST_PIN1:
    case FS_FIRST_PIN2:
        fake_flash_reset();
        (void)us_load(&s_us);
        fsm_init(&s_f, &s_us, false, s_t);
        card(MASTER, 4u);
        keys((st == FS_FIRST_PIN1) ? "1" : "1111#1");
        break;
    case FS_IDLE:
    default:
        break;
    }
    CHECK(s_f.st == st);
}

static void test_exit_from_every_state(void)
{
    for (unsigned st = 0u; st < (unsigned)FS__COUNT; st++) {
        goto_state((fsm_state_t)st);
        s_t += 10u;
        fsm_exit(&s_f, s_t, &s_o);
        CHECK(s_f.st == FS_UNLOCKED && fsm_bolt_open(&s_f) && s_o.beep == FB_GRANT);
        CHECK(logged(s_o.n_log - 1u, "EXIT", "-", "OK") && pin_wiped());
        if (st == (unsigned)FS_LOCKOUT) {
            CHECK(logged(0u, "LOCKOUT", "U01", "END") && s_f.fails == 0u);
        }
        if (st == (unsigned)FS_ADM_ADD_PIN1) {
            CHECK(logged(0u, "ADMIN", "U00", "EXIT"));
        }
        if (st == (unsigned)FS_DOOR_ALARM) {
            CHECK(logged(0u, "ALARM", "-", "CLEAR"));
            fsm_door(&s_f, false, s_t, &s_o);
        }
        tick_after(5000u);
        CHECK(s_f.st == FS_IDLE && !fsm_bolt_open(&s_f));
    }
}

static void test_time_wrap(void)
{
    fresh(0xFFFFFFFFu - 2000u);                          /* ms counter wraps mid-unlock */
    card(USER, 4u);
    keys("2580#");
    tick_after(4999u);
    CHECK(s_f.st == FS_UNLOCKED && s_t < 10000u);
    tick_after(1u);
    CHECK(s_f.st == FS_IDLE);
}

static void test_state_lines(void)
{
    char b[16];
    for (unsigned st = 0u; st < (unsigned)FS__COUNT; st++) {
        goto_state((fsm_state_t)st);
        const fsm_view_t v = fsm_view(&s_f, s_t);
        const size_t n = ui_state_line(b, sizeof b, &v);
        CHECK(n > 0u && n == strlen(b) && n <= 15u);
        CHECK(strcmp(fsm_state_name(s_f.st), "?") != 0);
    }
    goto_state(FS_ADM_DEL);
    keys("2");
    const fsm_view_t v = fsm_view(&s_f, s_t);
    (void)ui_state_line(b, sizeof b, &v);
    CHECK_STREQ(b, "DELETE U12");
}

int main(void)
{
    RUN(test_grant_and_relock);
    RUN(test_relock_after_door);
    RUN(test_door_alarm);
    RUN(test_unlock_with_open_door);
    RUN(test_denied_cancel_timeout);
    RUN(test_lockout);
    RUN(test_admin_add);
    RUN(test_admin_delete);
    RUN(test_admin_leave_and_timeout);
    RUN(test_admin_flash_error);
    RUN(test_first_master);
    RUN(test_exit_from_every_state);
    RUN(test_time_wrap);
    RUN(test_state_lines);
    return CHECK_DONE();
}
