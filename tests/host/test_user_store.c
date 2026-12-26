/*
 * DualKey - test_user_store.c
 * Origin: own.
 * Purpose: host tests for the A/B flash user table: load/save, limits, CRC, sequence
 *          wrap, corruption fallback (T-9) and power loss at every point of a save.
 * Requirements: FR-8, FR-9, O5, T-9.
 */
#include <string.h>

#include "check.h"
#include "fake_flash.h"
#include "user_store.h"

static user_store_t s_us;

static void uid_of(uint8_t n, uint8_t out[7])
{
    out[0] = n;                                   /* unique for every n */
    for (uint8_t i = 1u; i < 7u; i++) {
        out[i] = (uint8_t)(0xA0u + i);
    }
}

static bool same(const user_store_t *a, const user_store_t *b)
{
    return (a->seq == b->seq) && (memcmp(a->rec, b->rec, sizeof a->rec) == 0);
}

static void test_first_boot_and_ab(void)
{
    fake_flash_reset();
    CHECK(us_load(&s_us) == US_LOAD_EMPTY);
    CHECK(us_count(&s_us) == 0u && s_us.active == US_PAGE_NONE);
    uint8_t u[7];
    uint8_t idx = 99u;
    uid_of(1u, u);
    CHECK(us_add(&s_us, u, 4u, 0x11111111u, 0x0101u, true, &idx) == US_OK);
    CHECK(idx == 0u && s_us.active == 0u && s_us.seq == 1u);
    uid_of(2u, u);
    CHECK(us_add(&s_us, u, 7u, 0x22222222u, 0x0202u, false, &idx) == US_OK);
    CHECK(idx == 1u && s_us.active == 1u && s_us.seq == 2u);       /* alternates */

    user_store_t r;
    CHECK(us_load(&r) == US_LOAD_PAGE_B);                           /* newest valid */
    CHECK(same(&r, &s_us));
    CHECK(us_is_master(&r, 0u) && !us_is_master(&r, 1u));
    CHECK(us_find(&r, u, 7u) == 1);
    CHECK(us_find(&r, u, 4u) == -1);                                /* length matters */
    CHECK(us_get(&r, 1u)->pin_hash == 0x22222222u && us_get(&r, 1u)->salt == 0x0202u);
}

static void test_limits(void)
{
    fake_flash_reset();
    (void)us_load(&s_us);
    uint8_t u[7];
    uint8_t idx;
    for (uint8_t i = 0u; i < CFG_MAX_USERS; i++) {
        uid_of(i, u);
        CHECK(us_add(&s_us, u, 4u, i, (uint16_t)(i + 1u), false, &idx) == US_OK && idx == i);
    }
    uid_of(50u, u);
    CHECK(us_add(&s_us, u, 4u, 0u, 1u, false, &idx) == US_ERR_FULL);
    uid_of(3u, u);
    CHECK(us_add(&s_us, u, 4u, 0u, 1u, false, &idx) == US_ERR_DUP);
    CHECK(us_add(&s_us, u, 10u, 0u, 1u, false, &idx) == US_ERR_RANGE);
    CHECK(us_add(&s_us, u, 5u, 0u, 1u, false, &idx) == US_ERR_RANGE);
    CHECK(us_delete(&s_us, 5u) == US_OK);
    CHECK(us_delete(&s_us, 5u) == US_ERR_RANGE);                    /* already free */
    CHECK(us_delete(&s_us, CFG_MAX_USERS) == US_ERR_RANGE);
    uid_of(60u, u);
    CHECK(us_add(&s_us, u, 4u, 7u, 1u, false, &idx) == US_OK && idx == 5u);   /* reuse */
    user_store_t r;
    CHECK(us_load(&r) != US_LOAD_EMPTY && same(&r, &s_us) && us_count(&r) == CFG_MAX_USERS);
    /* T-9: 20 "power cycles" = 20 reloads, always 20 users */
    for (int k = 0; k < 20; k++) {
        CHECK(us_load(&r) != US_LOAD_CRC_FAIL && us_count(&r) == CFG_MAX_USERS);
    }
}

static void test_corruption_fallback(void)
{
    fake_flash_reset();
    (void)us_load(&s_us);
    uint8_t u[7];
    uint8_t idx;
    uid_of(1u, u);
    CHECK(us_add(&s_us, u, 4u, 1u, 1u, false, &idx) == US_OK);      /* A, seq 1 */
    uid_of(2u, u);
    CHECK(us_add(&s_us, u, 4u, 2u, 1u, false, &idx) == US_OK);      /* B, seq 2 */
    user_store_t r;
    g_flash[1][40] ^= 0x0004u;                                      /* flip 1 bit in B */
    CHECK(us_load(&r) == US_LOAD_PAGE_A);                           /* older but valid */
    CHECK(us_count(&r) == 1u && r.seq == 1u);
    g_flash[0][9] ^= 0x8000u;                                       /* A broken too */
    CHECK(us_load(&r) == US_LOAD_CRC_FAIL);
    CHECK(us_count(&r) == 0u);
    /* T-9 debugger corruption of page A while A is the newest */
    fake_flash_reset();
    (void)us_load(&s_us);
    for (uint8_t i = 0u; i < 3u; i++) {
        uid_of(i, u);
        CHECK(us_add(&s_us, u, 4u, i, 1u, false, &idx) == US_OK);   /* A, B, A */
    }
    CHECK(s_us.active == 0u);
    memset(g_flash[0], 0x00, 16);                                   /* header wiped */
    CHECK(us_load(&r) == US_LOAD_PAGE_B && us_count(&r) == 2u);
}

static void test_seq_wrap(void)
{
    fake_flash_reset();
    (void)us_load(&s_us);
    s_us.seq = 0xFFFFFFFEu;
    uint8_t u[7];
    uint8_t idx;
    uid_of(1u, u);
    CHECK(us_add(&s_us, u, 4u, 1u, 1u, false, &idx) == US_OK);      /* A, seq FFFFFFFF */
    uid_of(2u, u);
    CHECK(us_add(&s_us, u, 4u, 2u, 1u, false, &idx) == US_OK);      /* B, seq 0 */
    user_store_t r;
    CHECK(us_load(&r) == US_LOAD_PAGE_B && r.seq == 0u && us_count(&r) == 2u);
}

static void test_power_loss_everywhere(void)
{
    /* Build a store with 3 users on page A/B, then cut power at every half-word of
     * the next save and during its erase. After "reboot" the table must be exactly
     * the old one (save not finished) - never empty, never corrupt. */
    const size_t total_hw = 2u * US_WORDS;
    unsigned checked = 0u;
    for (long cut = -2; cut <= (long)total_hw; cut++) {
        fake_flash_reset();
        (void)us_load(&s_us);
        uint8_t u[7];
        uint8_t idx;
        for (uint8_t i = 0u; i < 3u; i++) {
            uid_of(i, u);
            CHECK(us_add(&s_us, u, 4u, i, 1u, false, &idx) == US_OK);
        }
        user_store_t before = s_us;
        if (cut == -2) {
            g_flash_cut_erase = 1;
        } else {
            g_flash_cut_after_hw = cut;                 /* -1 = no cut */
        }
        uid_of(9u, u);
        const us_err_t e = us_add(&s_us, u, 4u, 9u, 1u, false, &idx);
        user_store_t after_boot;
        const us_load_t l = us_load(&after_boot);
        CHECK(l == US_LOAD_PAGE_A || l == US_LOAD_PAGE_B);
        if ((cut == -1) || (cut == (long)total_hw)) {
            CHECK(e == US_OK);
            CHECK(same(&after_boot, &s_us) && us_count(&after_boot) == 4u);
        } else {
            CHECK(e == US_ERR_FLASH);
            CHECK(same(&s_us, &before));                /* RAM copy reverted */
            CHECK(same(&after_boot, &before));          /* old table survives */
        }
        checked++;
    }
    CHECK(checked == 2u * US_WORDS + 3u);
}

static void test_encode_decode(void)
{
    user_store_t a;
    memset(&a, 0, sizeof a);
    a.seq = 77u;
    a.rec[19].flags = US_FLAG_USED | US_FLAG_MASTER;
    a.rec[19].uid_len = 7u;
    memcpy(a.rec[19].uid, "\x04\x11\x22\x33\x44\x55\x66", 7u);
    a.rec[19].pin_hash = 0xCAFEBABEu;
    a.rec[19].salt = 0xBEEFu;
    uint32_t img[US_WORDS];
    us_encode(&a, img);
    CHECK(img[0] == US_MAGIC && img[1] == (1u | (1u << 16)) && img[2] == 77u);
    user_store_t b;
    CHECK(us_decode(img, &b));
    CHECK(same(&a, &b));
    uint32_t bad[US_WORDS];
    memcpy(bad, img, sizeof bad);
    bad[4] = 1u;                                       /* junk in a free slot */
    CHECK(!us_decode(bad, &b));
    memcpy(bad, img, sizeof bad);
    bad[1] = 1u | (2u << 16);                          /* wrong count */
    CHECK(!us_decode(bad, &b));
    memcpy(bad, img, sizeof bad);
    bad[0] ^= 1u;
    CHECK(!us_decode(bad, &b));
    /* a stored record never contains the PIN, only hash + salt: by construction the
     * record has no field for it (NFR-8). */
    CHECK(sizeof(user_rec_t) <= 20u);
}

int main(void)
{
    RUN(test_first_boot_and_ab);
    RUN(test_limits);
    RUN(test_corruption_fallback);
    RUN(test_seq_wrap);
    RUN(test_power_loss_everywhere);
    RUN(test_encode_decode);
    return CHECK_DONE();
}
