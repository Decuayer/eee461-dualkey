/*
 * DualKey - test_crc32.c
 * Origin: own.
 * Purpose: prove the host reference equals the STM32F1 CRC unit algorithm and
 *          differs from zlib crc32(), with independent test vectors.
 * Requirements: FR-8, T-9.
 */
#include <string.h>

#include "check.h"
#include "crc32_stm32_ref.h"
#include "port_crc32.h"

static void test_mpeg2_check_value(void)
{
    /* catalogued check value of CRC-32/MPEG-2 */
    CHECK(crc32_mpeg2_bytes((const uint8_t *)"123456789", 9u) == 0x0376E6E7u);
}

static void test_words_equal_big_endian_bytes(void)
{
    const uint8_t bytes[8] = { 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38 };
    const uint32_t words[2] = { 0x31323334u, 0x35363738u };   /* MSB first */
    CHECK(port_crc32_words(words, 2u) == crc32_mpeg2_bytes(bytes, 8u));
}

static void test_stm32_known_vector(void)
{
    /* Widely published STM32 CRC unit result for the single word 0x12345678
     * (e.g. ST community / AN4187 examples). */
    const uint32_t w = 0x12345678u;
    CHECK(port_crc32_words(&w, 1u) == 0xDF8A8A2Bu);
}

static void test_not_zlib(void)
{
    /* zlib crc32("123456789") = 0xCBF43926: the unit must not be confused with it */
    CHECK(crc32_mpeg2_bytes((const uint8_t *)"123456789", 9u) != 0xCBF43926u);
}

static void test_empty_and_detects_change(void)
{
    CHECK(port_crc32_words(NULL, 0u) == 0xFFFFFFFFu);       /* reset value */
    uint32_t a[4] = { 1u, 2u, 3u, 4u };
    const uint32_t c0 = port_crc32_words(a, 4u);
    a[2] ^= 0x00010000u;                                     /* one bit flipped */
    CHECK(port_crc32_words(a, 4u) != c0);
}

int main(void)
{
    RUN(test_mpeg2_check_value);
    RUN(test_words_equal_big_endian_bytes);
    RUN(test_stm32_known_vector);
    RUN(test_not_zlib);
    RUN(test_empty_and_detects_change);
    return CHECK_DONE();
}
