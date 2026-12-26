/*
 * DualKey - buzzer.c
 * Origin: own.
 * Purpose: table-driven buzzer patterns on top of port_buzzer.h (host-testable).
 * Requirements: FR-7, FR-12.
 */
#include "buzzer.h"

#include "config.h"
#include "port_buzzer.h"

typedef struct {
    uint16_t arr;     /* 0 = silence */
    uint8_t  ticks;   /* duration in 10 ms ticks */
} buz_step_t;

typedef struct {
    const buz_step_t *steps;
    uint8_t n;
    bool loop;
} buz_pattern_def_t;

#define TICKS(ms) ((uint8_t)((ms) / CFG_TICK_MS))

static const buz_step_t KEY_STEPS[]   = { { CFG_BUZ_ARR_2KHZ, TICKS(CFG_KEY_BEEP_MS) } };
static const buz_step_t DENY_STEPS[]  = { { CFG_BUZ_ARR_1KHZ, TICKS(CFG_DENY_TONE_MS) } };
static const buz_step_t GRANT_STEPS[] = { { CFG_BUZ_ARR_2KHZ, TICKS(100u) },
                                          { 0u, TICKS(50u) },
                                          { CFG_BUZ_ARR_2KHZ, TICKS(100u) } };
static const buz_step_t ALARM_STEPS[] = { { CFG_BUZ_ARR_4KHZ, TICKS(250u) },
                                          { 0u, TICKS(250u) } };

_Static_assert(CFG_DENY_TONE_MS / CFG_TICK_MS <= 255u, "deny tone must fit uint8_t ticks");

static const buz_pattern_def_t PATTERNS[BUZ__COUNT] = {
    [BUZ_KEY]   = { KEY_STEPS, 1u, false },
    [BUZ_DENY]  = { DENY_STEPS, 1u, false },
    [BUZ_GRANT] = { GRANT_STEPS, 3u, false },
    [BUZ_ALARM] = { ALARM_STEPS, 2u, true },
};

static volatile uint8_t s_request;          /* written by main, consumed by tick */
static volatile bool s_busy;
static const buz_pattern_def_t *s_pat;      /* tick (ISR) only */
static uint8_t s_step;
static uint8_t s_left;

void buzzer_init(void)
{
    s_request = BUZ_NONE;
    s_busy = false;
    s_pat = 0;
    s_step = 0u;
    s_left = 0u;
    port_buzzer_tone(0u);
}

void buzzer_play(buzzer_pattern_t p)
{
    if ((p > BUZ_NONE) && (p < BUZ_SILENCE)) {
        s_busy = true;
        s_request = (uint8_t)p;
    }
}

void buzzer_stop(void)
{
    s_request = BUZ_SILENCE;
}

bool buzzer_busy(void)
{
    return s_busy;
}

static void start_step(void)
{
    port_buzzer_tone(s_pat->steps[s_step].arr);
    s_left = s_pat->steps[s_step].ticks;
}

void buzzer_tick_10ms(void)
{
    const uint8_t req = s_request;
    if (req != BUZ_NONE) {
        s_request = BUZ_NONE;
        if (req == BUZ_SILENCE) {
            s_pat = 0;
            s_left = 0u;
            port_buzzer_tone(0u);
            s_busy = false;
        } else {
            s_pat = &PATTERNS[req];
            s_step = 0u;
            start_step();
        }
        return;
    }
    if ((s_pat == 0) || (s_left == 0u)) {
        return;
    }
    s_left--;
    if (s_left == 0u) {
        s_step++;
        if (s_step >= s_pat->n) {
            if (!s_pat->loop) {
                s_pat = 0;
                port_buzzer_tone(0u);
                s_busy = false;
                return;
            }
            s_step = 0u;
        }
        start_step();
    }
}
