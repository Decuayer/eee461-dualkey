/*
 * DualKey - access_fsm.c
 * Origin: own.
 * Purpose: access state machine (see access_fsm.h for the rules).
 * Requirements: FR-3, FR-4, FR-5, FR-9, FR-11, FR-12, NFR-8.
 */
#include "access_fsm.h"

#include <string.h>

#include "auth.h"
#include "protocol.h"
#include "protocol_codes.h"

static const char *const s_names[FS__COUNT] = {
    "IDLE", "PIN_ENTRY", "DENIED", "LOCKOUT", "UNLOCKED", "DOOR_ALARM", "ADMIN",
    "ADM_ADD_CARD", "ADM_ADD_PIN1", "ADM_ADD_PIN2", "ADM_DEL", "FIRST_PIN1", "FIRST_PIN2",
};

const char *fsm_state_name(fsm_state_t st)
{
    return (st < FS__COUNT) ? s_names[st] : "?";
}

static bool elapsed(uint32_t now, uint32_t since, uint32_t ms)
{
    return (uint32_t)(now - since) >= ms;
}

static void wipe_pin(fsm_t *f)
{
    auth_wipe(f->pin, sizeof f->pin);
    f->n_pin = 0u;
}

static void out_clear(fsm_out_t *out)
{
    memset(out, 0, sizeof *out);
}

static void out_log(fsm_out_t *out, const char *code, const char *id, const char *result)
{
    if (out->n_log < FSM_MAX_LOG) {
        fsm_log_t *l = &out->log[out->n_log++];
        l->code = code;
        (void)strncpy(l->id, id, FSM_ID_LEN - 1u);
        l->id[FSM_ID_LEN - 1u] = '\0';
        l->result = result;
    }
}

static void out_log_user(fsm_out_t *out, const char *code, uint8_t idx, const char *result)
{
    char id[FSM_ID_LEN];
    (void)proto_format_user(id, sizeof id, idx);
    out_log(out, code, id, result);
}

static void out_log_uid(fsm_out_t *out, const char *code, const fsm_t *f, const char *result)
{
    char id[FSM_ID_LEN];
    if (proto_format_uid2(id, sizeof id, f->uid, f->uid_len) == 0u) {
        (void)strcpy(id, EVT_ID_NONE);
    }
    out_log(out, code, id, result);
}

static void enter(fsm_t *f, fsm_state_t st, uint32_t now)
{
    f->st = st;
    f->t_enter = now;
    f->t_input = now;
}

static bool is_admin(fsm_state_t st)
{
    return (st >= FS_ADMIN) && (st <= FS_ADM_DEL);
}

static bool is_pin_state(fsm_state_t st)
{
    return (st == FS_PIN_ENTRY) || (st == FS_ADM_ADD_PIN1) || (st == FS_ADM_ADD_PIN2) ||
           (st == FS_FIRST_PIN1) || (st == FS_FIRST_PIN2);
}

static void unlock(fsm_t *f, uint32_t now)
{
    enter(f, FS_UNLOCKED, now);
    f->t_relock = now;                        /* closed door: relock 5 s from now */
    if (f->door_open) {
        f->t_door_open = now;
    }
}

static void go_idle(fsm_t *f, uint32_t now)
{
    wipe_pin(f);
    enter(f, FS_IDLE, now);
}

void fsm_init(fsm_t *f, user_store_t *us, bool door_open, uint32_t now)
{
    memset(f, 0, sizeof *f);
    f->us = us;
    f->door_open = door_open;
    f->t_door_open = now;
    f->entropy = 0x5A17u;
    enter(f, FS_IDLE, now);                   /* NFR-7: every reset starts locked */
}

void fsm_mix_entropy(fsm_t *f, uint32_t x)
{
    f->entropy = (f->entropy ^ x) * AUTH_FNV_PRIME + 0x9E37u;
}

void fsm_admin_activity(fsm_t *f, uint32_t now)
{
    if (is_admin(f->st)) {
        f->t_input = now;
    }
}

bool fsm_in_admin_menu(const fsm_t *f)
{
    return f->st == FS_ADMIN;
}

bool fsm_bolt_open(const fsm_t *f)
{
    return (f->st == FS_UNLOCKED) || (f->st == FS_DOOR_ALARM);
}

fsm_view_t fsm_view(const fsm_t *f, uint32_t now)
{
    fsm_view_t v;
    v.st = f->st;
    v.n_pin = (is_pin_state(f->st) || (f->st == FS_ADM_DEL)) ? f->n_pin : 0u;
    v.user = f->user;
    v.del_val = f->del_val;
    v.secs_left = 0u;
    if (f->st == FS_LOCKOUT) {
        const uint32_t gone = now - f->t_enter;
        v.secs_left = (gone >= CFG_LOCKOUT_MS) ? 0u : (CFG_LOCKOUT_MS - gone + 999u) / 1000u;
    }
    return v;
}

/* ---- card ---------------------------------------------------------------------- */

void fsm_card(fsm_t *f, const uint8_t *uid, uint8_t uid_len, uint32_t now, fsm_out_t *out)
{
    out_clear(out);
    if ((uid_len < 2u) || (uid_len > US_UID_MAX)) {
        return;                                /* 10-byte UIDs are not supported */
    }
    if (f->st == FS_IDLE) {
        memcpy(f->uid, uid, uid_len);
        f->uid_len = uid_len;
        if (us_count(f->us) == 0u) {
            wipe_pin(f);
            enter(f, FS_FIRST_PIN1, now);
            return;
        }
        const int idx = us_find(f->us, uid, uid_len);
        if (idx < 0) {
            out_log_uid(out, EVT_DENY, f, RES_UNKNOWN_CARD);
            out->beep = FB_DENY;
            enter(f, FS_DENIED, now);
            return;
        }
        f->user = (uint8_t)idx;
        wipe_pin(f);
        enter(f, FS_PIN_ENTRY, now);
    } else if (f->st == FS_ADM_ADD_CARD) {
        f->t_input = now;
        if (us_find(f->us, uid, uid_len) >= 0) {
            out->beep = FB_DENY;               /* already enrolled: tap another card */
            return;
        }
        memcpy(f->uid, uid, uid_len);
        f->uid_len = uid_len;
        wipe_pin(f);
        enter(f, FS_ADM_ADD_PIN1, now);
    } else {
        /* every other state ignores cards */
    }
}

/* ---- keys ---------------------------------------------------------------------- */

static void verify(fsm_t *f, uint32_t now, fsm_out_t *out)
{
    const user_rec_t *r = us_get(f->us, f->user);
    bool ok = false;
    if ((r != NULL) && (f->n_pin == CFG_PIN_DIGITS)) {
        ok = auth_hash_equal(auth_pin_hash(f->pin, CFG_PIN_DIGITS, r->salt), r->pin_hash);
    }
    wipe_pin(f);
    if (ok) {
        f->fails = 0u;
        if ((r->flags & US_FLAG_MASTER) != 0u) {
            out_log_user(out, EVT_ADMIN, f->user, RES_ENTER);
            out->beep = FB_GRANT;
            enter(f, FS_ADMIN, now);
        } else {
            out_log_user(out, EVT_GRANT, f->user, RES_OK);
            out->beep = FB_GRANT;
            unlock(f, now);
        }
        return;
    }
    f->fails++;
    out_log_user(out, EVT_DENY, f->user, RES_BAD_PIN);
    out->beep = FB_DENY;
    if (f->fails >= CFG_LOCKOUT_FAILS) {
        out_log_user(out, EVT_LOCKOUT, f->user, RES_START);
        enter(f, FS_LOCKOUT, now);
    } else {
        enter(f, FS_DENIED, now);
    }
}

/* Collects digits; returns true when '#' ended a complete PIN. */
static bool pin_key(fsm_t *f, char key)
{
    if ((key >= '0') && (key <= '9')) {
        if (f->n_pin < CFG_PIN_DIGITS) {
            f->pin[f->n_pin++] = key;
        }
        return false;
    }
    return key == '#';
}

/* Enrolment PIN steps (admin add and first master). */
static void enrol_pin_key(fsm_t *f, char key, uint32_t now, bool master, fsm_out_t *out)
{
    const bool first = (f->st == FS_ADM_ADD_PIN1) || (f->st == FS_FIRST_PIN1);
    if (!pin_key(f, key)) {
        return;
    }
    if (f->n_pin != CFG_PIN_DIGITS) {          /* '#' too early: start this PIN again */
        wipe_pin(f);
        out->beep = FB_DENY;
        return;
    }
    if (first) {
        f->new_salt = auth_make_salt(f->entropy ^ now);
        f->pin1_hash = auth_pin_hash(f->pin, CFG_PIN_DIGITS, f->new_salt);
        wipe_pin(f);
        enter(f, master ? FS_FIRST_PIN2 : FS_ADM_ADD_PIN2, now);
        return;
    }
    const bool same = auth_hash_equal(auth_pin_hash(f->pin, CFG_PIN_DIGITS, f->new_salt),
                                      f->pin1_hash);
    wipe_pin(f);
    if (!same) {
        out->beep = FB_DENY;                   /* repeat did not match: enter both again */
        enter(f, master ? FS_FIRST_PIN1 : FS_ADM_ADD_PIN1, now);
        return;
    }
    uint8_t idx = 0u;
    const us_err_t e = us_add(f->us, f->uid, f->uid_len, f->pin1_hash, f->new_salt, master, &idx);
    f->pin1_hash = 0u;
    if (e != US_OK) {
        out->beep = FB_DENY;
        if (master) {
            go_idle(f, now);
        } else {
            enter(f, FS_ADMIN, now);
        }
        return;
    }
    out_log_user(out, EVT_ENROL, idx, RES_OK);
    if (!master) {
        out_log_user(out, EVT_ADMIN, f->user, RES_EXIT);
    }
    out->beep = FB_GRANT;
    go_idle(f, now);
}

static void admin_del_key(fsm_t *f, char key, uint32_t now, fsm_out_t *out)
{
    if ((key >= '0') && (key <= '9')) {
        if (f->n_pin < 2u) {
            f->del_val = (uint8_t)(f->del_val * 10u + (uint8_t)(key - '0'));
            f->n_pin++;
        }
        return;
    }
    if (key != '#') {
        return;
    }
    const uint8_t idx = f->del_val;
    const bool ok = (f->n_pin > 0u) && (idx < CFG_MAX_USERS) && us_used(f->us, idx) &&
                    !us_is_master(f->us, idx) && (us_delete(f->us, idx) == US_OK);
    f->n_pin = 0u;
    f->del_val = 0u;
    if (!ok) {
        out->beep = FB_DENY;                   /* no such user / master / flash error */
        return;
    }
    out_log_user(out, EVT_DELETE, idx, RES_OK);
    out_log_user(out, EVT_ADMIN, f->user, RES_EXIT);
    out->beep = FB_GRANT;
    go_idle(f, now);
}

void fsm_key(fsm_t *f, char key, uint32_t now, fsm_out_t *out)
{
    out_clear(out);
    switch (f->st) {
    case FS_PIN_ENTRY:
        f->t_input = now;
        if (key == '*') {
            out_log_user(out, EVT_DENY, f->user, RES_CANCEL);
            go_idle(f, now);
        } else if (pin_key(f, key)) {
            verify(f, now, out);
        } else {
            /* digit stored or A..D ignored */
        }
        break;
    case FS_FIRST_PIN1:
    case FS_FIRST_PIN2:
        f->t_input = now;
        if (key == '*') {
            out_log_uid(out, EVT_DENY, f, RES_CANCEL);
            go_idle(f, now);
        } else {
            enrol_pin_key(f, key, now, true, out);
        }
        break;
    case FS_ADMIN:
        f->t_input = now;
        if (key == 'A') {
            enter(f, FS_ADM_ADD_CARD, now);
        } else if (key == 'B') {
            f->n_pin = 0u;
            f->del_val = 0u;
            enter(f, FS_ADM_DEL, now);
        } else if (key == '*') {
            out_log_user(out, EVT_ADMIN, f->user, RES_EXIT);
            go_idle(f, now);
        } else {
            /* other keys ignored in the menu */
        }
        break;
    case FS_ADM_ADD_CARD:
    case FS_ADM_ADD_PIN1:
    case FS_ADM_ADD_PIN2:
    case FS_ADM_DEL:
        f->t_input = now;
        if (key == '*') {
            wipe_pin(f);
            f->del_val = 0u;
            enter(f, FS_ADMIN, now);
        } else if (f->st == FS_ADM_DEL) {
            admin_del_key(f, key, now, out);
        } else if (f->st != FS_ADM_ADD_CARD) {
            enrol_pin_key(f, key, now, false, out);
        } else {
            /* waiting for the new card */
        }
        break;
    default:
        break;                                 /* IDLE, DENIED, LOCKOUT, UNLOCKED, ALARM */
    }
}

/* ---- exit button, door, time ---------------------------------------------------- */

void fsm_exit(fsm_t *f, uint32_t now, fsm_out_t *out)
{
    out_clear(out);
    if (is_admin(f->st)) {
        out_log_user(out, EVT_ADMIN, f->user, RES_EXIT);
    } else if (f->st == FS_LOCKOUT) {
        out_log_user(out, EVT_LOCKOUT, f->user, RES_END);
        f->fails = 0u;
    } else if (f->st == FS_DOOR_ALARM) {
        out_log(out, EVT_ALARM, EVT_ID_NONE, RES_CLEAR);
    } else {
        /* no extra frame */
    }
    wipe_pin(f);
    f->pin1_hash = 0u;
    out_log(out, EVT_EXIT, EVT_ID_NONE, RES_OK);
    out->beep = FB_GRANT;
    unlock(f, now);
}

void fsm_door(fsm_t *f, bool open, uint32_t now, fsm_out_t *out)
{
    out_clear(out);
    if (open == f->door_open) {
        return;
    }
    f->door_open = open;
    if (open) {
        f->t_door_open = now;
        return;
    }
    if (f->st == FS_UNLOCKED) {
        f->t_relock = now;
    } else if (f->st == FS_DOOR_ALARM) {
        out_log(out, EVT_ALARM, EVT_ID_NONE, RES_CLEAR);
        out_log(out, EVT_RELOCK, EVT_ID_NONE, RES_OK);
        out->beep = FB_SILENCE;
        go_idle(f, now);
    } else {
        /* door closed while locked: nothing to do */
    }
}

void fsm_tick(fsm_t *f, uint32_t now, fsm_out_t *out)
{
    out_clear(out);
    switch (f->st) {
    case FS_PIN_ENTRY:
        if (elapsed(now, f->t_input, CFG_PIN_TIMEOUT_MS)) {
            out_log_user(out, EVT_DENY, f->user, RES_TIMEOUT);
            go_idle(f, now);
        }
        break;
    case FS_FIRST_PIN1:
    case FS_FIRST_PIN2:
        if (elapsed(now, f->t_input, CFG_PIN_TIMEOUT_MS)) {
            out_log_uid(out, EVT_DENY, f, RES_TIMEOUT);
            f->pin1_hash = 0u;
            go_idle(f, now);
        }
        break;
    case FS_DENIED:
        if (elapsed(now, f->t_enter, CFG_DENIED_MS)) {
            go_idle(f, now);
        }
        break;
    case FS_LOCKOUT:
        if (elapsed(now, f->t_enter, CFG_LOCKOUT_MS)) {
            out_log_user(out, EVT_LOCKOUT, f->user, RES_END);
            f->fails = 0u;
            go_idle(f, now);
        }
        break;
    case FS_UNLOCKED:
        if (f->door_open) {
            if (elapsed(now, f->t_door_open, CFG_DOOR_ALARM_MS)) {
                out_log(out, EVT_ALARM, EVT_ID_NONE, RES_DOOR_OPEN);
                out->beep = FB_ALARM;
                enter(f, FS_DOOR_ALARM, now);
            }
        } else if (elapsed(now, f->t_relock, CFG_RELOCK_MS)) {
            out_log(out, EVT_RELOCK, EVT_ID_NONE, RES_OK);
            go_idle(f, now);
        } else {
            /* waiting */
        }
        break;
    case FS_ADMIN:
    case FS_ADM_ADD_CARD:
    case FS_ADM_ADD_PIN1:
    case FS_ADM_ADD_PIN2:
    case FS_ADM_DEL:
        if (elapsed(now, f->t_input, CFG_ADMIN_TIMEOUT_MS)) {
            out_log_user(out, EVT_ADMIN, f->user, RES_TIMEOUT);
            f->pin1_hash = 0u;
            f->del_val = 0u;
            go_idle(f, now);
        }
        break;
    default:
        break;
    }
}
