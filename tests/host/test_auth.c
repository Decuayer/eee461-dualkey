/*
 * DualKey - test_auth.c
 * Origin: own.
 * Purpose: host tests for FNV-1a, salted PIN hashes, PIN format, compare and wipe.
 * Requirements: FR-3, NFR-8, T-4.
 */
#include <string.h>

#include "auth.h"
#include "check.h"

static void test_fnv_vectors(void)
{
    /* published FNV-1a 32-bit test vectors (Fowler/Noll/Vo reference) */
    CHECK(fnv1a32(NULL, 0u, AUTH_FNV_OFFSET) == 0x811C9DC5u);
    CHECK(fnv1a32((const uint8_t *)"a", 1u, AUTH_FNV_OFFSET) == 0xE40C292Cu);
    CHECK(fnv1a32((const uint8_t *)"foobar", 6u, AUTH_FNV_OFFSET) == 0xBF9CF968u);
}

static void test_pin_hash(void)
{
    const uint32_t h1 = auth_pin_hash("1234", 4u, 0x1234u);
    CHECK(h1 == auth_pin_hash("1234", 4u, 0x1234u));            /* deterministic */
    CHECK(h1 != auth_pin_hash("1235", 4u, 0x1234u));            /* PIN matters   */
    CHECK(h1 != auth_pin_hash("1234", 4u, 0x1235u));            /* salt matters  */
    /* definition: FNV-1a over salt LE bytes then the digits */
    const uint8_t buf[6] = { 0x34, 0x12, '1', '2', '3', '4' };
    CHECK(h1 == fnv1a32(buf, 6u, AUTH_FNV_OFFSET));
    /* all 10^4 PINs under one salt: count collisions (32-bit hash: expect none) */
    static uint32_t seen[10000];
    char pin[5];
    unsigned coll = 0u;
    for (unsigned v = 0u; v < 10000u; v++) {
        pin[0] = (char)('0' + v / 1000u);
        pin[1] = (char)('0' + (v / 100u) % 10u);
        pin[2] = (char)('0' + (v / 10u) % 10u);
        pin[3] = (char)('0' + v % 10u);
        seen[v] = auth_pin_hash(pin, 4u, 0xBEEFu);
        for (unsigned w = 0u; w < v; w++) {
            if (seen[w] == seen[v]) {
                coll++;
            }
        }
    }
    CHECK(coll == 0u);
}

static void test_format(void)
{
    CHECK(auth_pin_format_ok("0000", 4u));
    CHECK(auth_pin_format_ok("9876", 4u));
    CHECK(!auth_pin_format_ok("123", 3u));
    CHECK(!auth_pin_format_ok("12345", 5u));
    CHECK(!auth_pin_format_ok("12a4", 4u));
    CHECK(!auth_pin_format_ok("12#4", 4u));
    CHECK(!auth_pin_format_ok(NULL, 4u));
}

static void test_compare_and_wipe(void)
{
    CHECK(auth_hash_equal(0xDEADBEEFu, 0xDEADBEEFu));
    CHECK(!auth_hash_equal(0xDEADBEEFu, 0xDEADBEEEu));
    CHECK(!auth_hash_equal(0xDEADBEEFu, 0x5EADBEEFu));
    CHECK(!auth_hash_equal(0u, 0x00010000u));
    char pin[5] = "4711";
    auth_wipe(pin, sizeof pin);
    for (size_t i = 0u; i < sizeof pin; i++) {
        CHECK(pin[i] == 0);
    }
}

static void test_salt(void)
{
    CHECK(auth_make_salt(0u) != 0u);
    CHECK(auth_make_salt(1u) != auth_make_salt(2u));
    unsigned zero = 0u;
    for (uint32_t e = 0u; e < 100000u; e++) {
        if (auth_make_salt(e) == 0u) {
            zero++;
        }
    }
    CHECK(zero == 0u);
}

int main(void)
{
    RUN(test_fnv_vectors);
    RUN(test_pin_hash);
    RUN(test_format);
    RUN(test_compare_and_wipe);
    RUN(test_salt);
    return CHECK_DONE();
}
