/*
 * DualKey - test_key_debounce.c
 * Origin: own.
 * Purpose: host tests for the 2-sample keypad debounce (app/key_debounce.c).
 * Requirements: FR-2 (20 ms debounce, 0 missed / double keys at 5 keys/s), T-2.
 */
#include <string.h>

#include "check.h"
#include "key_debounce.h"

/* Feed a raw sequence, return how many keys were accepted, store them in out[]. */
static unsigned feed(key_debounce_t *kd, const uint8_t *raw, size_t n, uint8_t *out)
{
    unsigned k = 0u;
    for (size_t i = 0u; i < n; i++) {
        const uint8_t c = kd_step(kd, raw[i]);
        if (c != 0u) {
            out[k++] = c;
        }
    }
    return k;
}

static void test_clean_press_accepted_on_second_scan(void)
{
    key_debounce_t kd;
    kd_init(&kd);
    CHECK(kd_step(&kd, 5u) == 0u);      /* first scan: not yet */
    CHECK(kd_step(&kd, 5u) == 5u);      /* second equal scan: 20 ms */
    for (int i = 0; i < 100; i++) {     /* held 1 s: reported once */
        CHECK(kd_step(&kd, 5u) == 0u);
    }
}

static void test_bouncy_press_and_release_gives_one_key(void)
{
    key_debounce_t kd;
    kd_init(&kd);
    const uint8_t seq[] = { 7, 0, 7, 0, 7, 7, 7, 7, 0, 7, 0, 7, 0, 0, 0 };
    uint8_t out[16];
    CHECK(feed(&kd, seq, sizeof seq, out) == 1u);
    CHECK(out[0] == 7u);
}

static void test_single_scan_glitch_ignored(void)
{
    key_debounce_t kd;
    kd_init(&kd);
    const uint8_t seq[] = { 0, 3, 0, 0, 9, 0, 0 };
    uint8_t out[8];
    CHECK(feed(&kd, seq, sizeof seq, out) == 0u);
}

static void test_release_needs_two_empty_scans(void)
{
    key_debounce_t kd;
    kd_init(&kd);
    const uint8_t seq[] = { 2, 2, 0, 2, 2 };   /* one empty scan is a bounce */
    uint8_t out[8];
    CHECK(feed(&kd, seq, sizeof seq, out) == 1u);
    CHECK(kd_step(&kd, 0u) == 0u);
    CHECK(kd_step(&kd, 0u) == 0u);             /* released now */
    CHECK(kd_step(&kd, 2u) == 0u);
    CHECK(kd_step(&kd, 2u) == 2u);             /* new press */
}

static void test_multi_key_never_accepted(void)
{
    key_debounce_t kd;
    kd_init(&kd);
    for (int i = 0; i < 10; i++) {
        CHECK(kd_step(&kd, KD_RAW_MULTI) == 0u);
    }
    /* first key down, second added: no second report, no release */
    CHECK(kd_step(&kd, 0u) == 0u);
    CHECK(kd_step(&kd, 0u) == 0u);
    CHECK(kd_step(&kd, 4u) == 0u);
    CHECK(kd_step(&kd, 4u) == 4u);
    CHECK(kd_step(&kd, KD_RAW_MULTI) == 0u);
    CHECK(kd_step(&kd, KD_RAW_MULTI) == 0u);
    CHECK(kd_step(&kd, 8u) == 0u);
    CHECK(kd_step(&kd, 8u) == 0u);             /* still no roll-over report */
}

static void test_invalid_code_rejected(void)
{
    key_debounce_t kd;
    kd_init(&kd);
    CHECK(kd_step(&kd, 17u) == 0u);
    CHECK(kd_step(&kd, 17u) == 0u);
}

/* T-2 model: each of 16 keys 10 times at 5 keys/s (200 ms per key: 100 ms down,
 * 100 ms up = 10 + 10 scans), with 2 bounce scans at every edge. Expect 160/160. */
static void test_t2_model_160_keys(void)
{
    key_debounce_t kd;
    kd_init(&kd);
    unsigned ok = 0u;
    unsigned total = 0u;
    for (uint8_t key = 1u; key <= 16u; key++) {
        for (int rep = 0; rep < 10; rep++) {
            uint8_t seq[20];
            for (int i = 0; i < 20; i++) {
                seq[i] = (i < 10) ? key : 0u;
            }
            seq[1] = 0u;                         /* bounce after press  */
            seq[11] = key;                       /* bounce after release */
            uint8_t out[20];
            const unsigned n = feed(&kd, seq, sizeof seq, out);
            total += n;
            if ((n == 1u) && (out[0] == key)) {
                ok++;
            }
        }
    }
    CHECK(ok == 160u);
    CHECK(total == 160u);                        /* 0 double keys */
}

static void test_legend(void)
{
    const char *want = "123A456B789C*0#D";
    for (uint8_t c = 1u; c <= 16u; c++) {
        CHECK(kd_code_to_char(c) == want[c - 1u]);
    }
    CHECK(kd_code_to_char(0u) == '\0');
    CHECK(kd_code_to_char(17u) == '\0');
    CHECK(strlen(want) == 16u);
}

int main(void)
{
    RUN(test_clean_press_accepted_on_second_scan);
    RUN(test_bouncy_press_and_release_gives_one_key);
    RUN(test_single_scan_glitch_ignored);
    RUN(test_release_needs_two_empty_scans);
    RUN(test_multi_key_never_accepted);
    RUN(test_invalid_code_rejected);
    RUN(test_t2_model_160_keys);
    RUN(test_legend);
    return CHECK_DONE();
}
