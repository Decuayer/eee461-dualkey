/*
 * DualKey - test_buzzer.c
 * Origin: own.
 * Purpose: host tests for devices/buzzer.c: tone frequency (ARR) and exact burst
 *          lengths in 10 ms ticks.
 * Requirements: FR-7 (2 kHz 100 ms key beep, 1 kHz 1 s deny tone, +-5 ms), FR-12 (4 kHz), T-8.
 */
#include "buzzer.h"
#include "check.h"
#include "config.h"
#include "fake_buzzer.h"

static void run_ticks(unsigned n)
{
    for (unsigned i = 0u; i < n; i++) {
        fake_buzzer_now++;
        buzzer_tick_10ms();
    }
}

/* Length in ticks of the tone that started at fake_tones[i]. */
static unsigned tone_len(unsigned i)
{
    return fake_tones[i + 1u].tick - fake_tones[i].tick;
}

static void test_idle(void)
{
    fake_buzzer_reset();
    buzzer_init();
    CHECK(fake_buzzer_arr == 0u);
    fake_tone_count = 0u;
    run_ticks(50u);
    CHECK(fake_tone_count == 0u);
    CHECK(!buzzer_busy());
}

static void test_key_beep(void)
{
    fake_buzzer_reset();
    buzzer_init();
    fake_tone_count = 0u;
    buzzer_play(BUZ_KEY);
    CHECK(buzzer_busy());
    CHECK(fake_tone_count == 0u);            /* starts at the next tick, not now */
    run_ticks(20u);
    CHECK(fake_tone_count == 2u);
    CHECK(fake_tones[0].arr == CFG_BUZ_ARR_2KHZ && fake_tones[0].tick == 1u);
    CHECK(fake_tones[1].arr == 0u);
    CHECK(tone_len(0u) * CFG_TICK_MS == 100u);   /* exactly 100 ms */
    CHECK(!buzzer_busy());
}

static void test_deny_tone(void)
{
    fake_buzzer_reset();
    buzzer_init();
    fake_tone_count = 0u;
    buzzer_play(BUZ_DENY);
    run_ticks(150u);
    CHECK(fake_tone_count == 2u);
    CHECK(fake_tones[0].arr == CFG_BUZ_ARR_1KHZ);
    CHECK(tone_len(0u) * CFG_TICK_MS == 1000u);  /* exactly 1 s */
}

static void test_grant(void)
{
    fake_buzzer_reset();
    buzzer_init();
    fake_tone_count = 0u;
    buzzer_play(BUZ_GRANT);
    run_ticks(60u);
    CHECK(fake_tone_count == 4u);
    CHECK(fake_tones[0].arr == CFG_BUZ_ARR_2KHZ && tone_len(0u) == 10u);
    CHECK(fake_tones[1].arr == 0u && tone_len(1u) == 5u);
    CHECK(fake_tones[2].arr == CFG_BUZ_ARR_2KHZ && tone_len(2u) == 10u);
    CHECK(fake_tones[3].arr == 0u);
}

static void test_alarm_loops_until_stopped(void)
{
    fake_buzzer_reset();
    buzzer_init();
    fake_tone_count = 0u;
    buzzer_play(BUZ_ALARM);
    run_ticks(200u);                          /* 2 s = 4 on/off cycles */
    CHECK(buzzer_busy());
    CHECK(fake_tones[0].arr == CFG_BUZ_ARR_4KHZ && tone_len(0u) == 25u);
    CHECK(fake_tones[1].arr == 0u && tone_len(1u) == 25u);
    CHECK(fake_tones[2].arr == CFG_BUZ_ARR_4KHZ);
    buzzer_stop();
    run_ticks(1u);
    CHECK(fake_buzzer_arr == 0u);
    CHECK(!buzzer_busy());
    const unsigned n = fake_tone_count;
    run_ticks(100u);
    CHECK(fake_tone_count == n);              /* stays silent */
}

static void test_replace_pattern(void)
{
    fake_buzzer_reset();
    buzzer_init();
    fake_tone_count = 0u;
    buzzer_play(BUZ_DENY);
    run_ticks(30u);
    buzzer_play(BUZ_KEY);                     /* new request replaces the old one */
    run_ticks(30u);
    CHECK(fake_tones[1].arr == CFG_BUZ_ARR_2KHZ);
    CHECK(fake_tones[2].arr == 0u && tone_len(1u) == 10u);
    CHECK(!buzzer_busy());
}

int main(void)
{
    RUN(test_idle);
    RUN(test_key_beep);
    RUN(test_deny_tone);
    RUN(test_grant);
    RUN(test_alarm_loops_until_stopped);
    RUN(test_replace_pattern);
    return CHECK_DONE();
}
