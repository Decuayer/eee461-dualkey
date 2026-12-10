/*
 * DualKey - access_fsm.h
 * Origin: own.
 * Purpose: access state machine of proposal 7.1 / Fig. 3 (pure C, host-tested): card +
 *          PIN, lockout, relock, door alarm, admin enrolment, exit button.
 * Requirements: FR-3, FR-4, FR-5, FR-9, FR-11, FR-12, NFR-8; tests T-4..T-6, T-10, T-12, T-13.
 *
 * Inputs are events with the current ms time; fsm_tick() runs the timeouts. Outputs:
 *  - levels derived from the state: fsm_bolt_open() (servo + LEDs), fsm_view() (OLED);
 *  - edges per call in fsm_out_t: log frames (code/id/result) and one beep request.
 * The FSM never touches hardware; main applies the outputs.
 *
 * Rules (proposal values in app/config.h; interpretations marked *):
 *  IDLE       known card -> PIN_ENTRY; unknown card -> DENIED (DENY UID:xxxx UNKNOWN_CARD);
 *             * empty user table: any card -> FIRST_PIN1 (first card becomes master U00).
 *  PIN_ENTRY  digits (max 4, extra ignored), '#' -> verify, '*' -> IDLE (DENY CANCEL),
 *             * 10 s without a key -> IDLE (DENY TIMEOUT). '#' with < 4 digits is a wrong PIN.
 *  verify     user -> UNLOCKED (GRANT); master -> ADMIN (ADMIN ENTER); wrong: n += 1,
 *             n < 3 -> DENIED 2 s, n = 3 -> LOCKOUT 30 s (LOCKOUT START/END), then n = 0.
 *             n counts consecutive wrong PINs of any card; a grant resets it.
 *  UNLOCKED   relock 5 s after the door is closed (* or after unlocking, if it never
 *             opened); door open > 15 s -> DOOR_ALARM. Cards and keys ignored.
 *  DOOR_ALARM door closed -> ALARM CLEAR, RELOCK, IDLE (Fig. 3: door closed -> IDLE).
 *  ADMIN      * 'A' add: tap new card, PIN + '#', PIN again + '#' -> ENROL Uxx -> IDLE;
 *             * 'B' delete: user number (1-2 digits) + '#' -> DELETE Uxx -> IDLE
 *             (a master cannot be deleted); '*' leaves a sub-step / ADMIN (ADMIN EXIT);
 *             30 s without input -> ADMIN TIMEOUT. UART commands are accepted in the
 *             ADMIN menu and restart the 30 s (fsm_admin_activity).
 *  global     exit button: any state -> UNLOCKED (EXIT OK), also LOCKOUT (ends it).
 */
#ifndef DUALKEY_ACCESS_FSM_H
#define DUALKEY_ACCESS_FSM_H

#include <stdbool.h>
#include <stdint.h>

#include "config.h"
#include "user_store.h"

typedef enum {
    FS_IDLE = 0,
    FS_PIN_ENTRY,
    FS_DENIED,
    FS_LOCKOUT,
    FS_UNLOCKED,
    FS_DOOR_ALARM,
    FS_ADMIN,           /* menu: A add, B delete, * leave */
    FS_ADM_ADD_CARD,
    FS_ADM_ADD_PIN1,
    FS_ADM_ADD_PIN2,
    FS_ADM_DEL,
    FS_FIRST_PIN1,      /* empty table: PIN for the first (master) card */
    FS_FIRST_PIN2,
    FS__COUNT
} fsm_state_t;

typedef enum {
    FB_NONE = 0,
    FB_GRANT,           /* 2 x 100 ms 2 kHz  */
    FB_DENY,            /* 1 s 1 kHz         */
    FB_ALARM,           /* 4 kHz, repeating  */
    FB_SILENCE,
} fsm_beep_t;

#define FSM_ID_LEN  10u  /* "UID:9A3F" + NUL */
#define FSM_MAX_LOG 4u

typedef struct {
    const char *code;
    char        id[FSM_ID_LEN];
    const char *result;
} fsm_log_t;

typedef struct {
    fsm_log_t  log[FSM_MAX_LOG];
    uint8_t    n_log;
    fsm_beep_t beep;
} fsm_out_t;

typedef struct {
    fsm_state_t st;
    uint8_t     n_pin;      /* digits entered (PIN states) or typed (ADM_DEL)        */
    uint8_t     user;       /* current card's user / master in admin                 */
    uint8_t     del_val;    /* ADM_DEL: user number typed so far (not a secret)      */
    uint32_t    secs_left;  /* LOCKOUT countdown                                     */
} fsm_view_t;

typedef struct {
    user_store_t *us;
    fsm_state_t   st;
    uint32_t      t_enter;          /* state entry time                          */
    uint32_t      t_input;          /* last key/card time (inactivity timeouts)  */
    bool          door_open;
    uint32_t      t_door_open;
    uint32_t      t_relock;         /* unlock or last door-closed time           */
    uint8_t       fails;            /* consecutive wrong PINs                    */
    uint8_t       user;
    uint8_t       uid[US_UID_MAX];  /* card being enrolled / unknown card        */
    uint8_t       uid_len;
    char          pin[CFG_PIN_DIGITS];
    uint8_t       n_pin;
    uint32_t      pin1_hash;        /* enrolment: hash of the first PIN entry    */
    uint16_t      new_salt;
    uint8_t       del_val;
    uint32_t      entropy;
} fsm_t;

void fsm_init(fsm_t *f, user_store_t *us, bool door_open, uint32_t now);

void fsm_card(fsm_t *f, const uint8_t *uid, uint8_t uid_len, uint32_t now, fsm_out_t *out);
void fsm_key(fsm_t *f, char key, uint32_t now, fsm_out_t *out);
void fsm_exit(fsm_t *f, uint32_t now, fsm_out_t *out);
void fsm_door(fsm_t *f, bool open, uint32_t now, fsm_out_t *out);
void fsm_tick(fsm_t *f, uint32_t now, fsm_out_t *out);

/* UART admin command accepted: restart the 30 s admin timeout. */
void fsm_admin_activity(fsm_t *f, uint32_t now);
/* Mix a changing value into the salt source (called by main with TIM4 us). */
void fsm_mix_entropy(fsm_t *f, uint32_t x);

bool fsm_in_admin_menu(const fsm_t *f);   /* UART commands allowed               */
bool fsm_bolt_open(const fsm_t *f);       /* servo 1500 us, green LED            */
fsm_view_t fsm_view(const fsm_t *f, uint32_t now);
const char *fsm_state_name(fsm_state_t st);

#endif /* DUALKEY_ACCESS_FSM_H */
