/*
 * DualKey - test_protocol.c
 * Origin: own.
 * Purpose: host tests for app/protocol.c. Expected frames were generated with
 *          the merged PC logger (tools/logger/dualkey_protocol.py build_frame),
 *          so firmware and logger are proven bit-compatible.
 * Requirements: FR-10, NFR-8; tests T-11, T-21.
 */
#include <stdint.h>
#include <string.h>

#include "check.h"
#include "protocol.h"
#include "protocol_codes.h"

static uint8_t crc_str(const char *s)
{
    return proto_crc8((const uint8_t *)s, strlen(s), 0u);
}

static void test_crc8_vectors(void)
{
    CHECK(crc_str("123456789") == 0xF4u);           /* CRC-8/SMBUS check value */
    CHECK(crc_str("") == 0x00u);
    /* Proposal 7.5 shows "*5A" for this body; the real CRC-8 is 0x05.
     * Listed under "Deviations from proposal" in docs/STATUS.md. */
    CHECK(crc_str("EVT,123456,GRANT,U03,OK") == 0x05u);
    CHECK(crc_str("EVT,123456,GRANT,U03,OK") != 0x5Au);
    /* incremental use gives the same result */
    const uint8_t part = proto_crc8((const uint8_t *)"1234", 4u, 0u);
    CHECK(proto_crc8((const uint8_t *)"56789", 5u, part) == 0xF4u);
}

static void test_build_matches_logger(void)
{
    char out[PROTO_MAX_LINE];
    CHECK(proto_build(out, sizeof out, "CMD,LIST") == strlen("$CMD,LIST*9B\r\n"));
    CHECK_STREQ(out, "$CMD,LIST*9B\r\n");
    CHECK(proto_build(out, sizeof out, "ACK,LIST,2,U03,U07") > 0u);
    CHECK_STREQ(out, "$ACK,LIST,2,U03,U07*2B\r\n");
    CHECK(proto_build(out, sizeof out, "NAK,CRC") > 0u);
    CHECK_STREQ(out, "$NAK,CRC*BE\r\n");
    CHECK(proto_build(out, sizeof out, "CMD,DEL,5") > 0u);
    CHECK_STREQ(out, "$CMD,DEL,5*5D\r\n");
}

static void test_build_evt(void)
{
    char out[PROTO_MAX_LINE];
    CHECK(proto_build_evt(out, sizeof out, 123456u, EVT_GRANT, "U03", RES_OK) > 0u);
    CHECK_STREQ(out, "$EVT,123456,GRANT,U03,OK*05\r\n");
    CHECK(proto_build_evt(out, sizeof out, 0u, EVT_BOOT, EVT_ID_NONE, RES_RST_POR) > 0u);
    CHECK_STREQ(out, "$EVT,0,BOOT,-,POR*64\r\n");
    CHECK(proto_build_evt(out, sizeof out, 4294967295u, EVT_DENY, "UID:9A3F",
                          RES_UNKNOWN_CARD) > 0u);
    CHECK_STREQ(out, "$EVT,4294967295,DENY,UID:9A3F,UNKNOWN_CARD*F3\r\n");
}

static void test_build_rejects(void)
{
    char out[PROTO_MAX_LINE];
    /* NFR-8 guard: a bare 4-digit id or result looks like a leaked PIN */
    CHECK(proto_build_evt(out, sizeof out, 5u, EVT_DENY, "4321", RES_BAD_PIN) == 0u);
    CHECK(out[0] == '\0');
    CHECK(proto_build_evt(out, sizeof out, 5u, EVT_DENY, "U01", "1234") == 0u);
    /* t_ms may be 4 digits: it is not a PIN field */
    CHECK(proto_build_evt(out, sizeof out, 1234u, EVT_GRANT, "U01", RES_OK) > 0u);
    /* separators / framing characters inside a field */
    CHECK(proto_build_evt(out, sizeof out, 1u, "GR,ANT", "U01", RES_OK) == 0u);
    CHECK(proto_build_evt(out, sizeof out, 1u, EVT_GRANT, "U*1", RES_OK) == 0u);
    CHECK(proto_build_evt(out, sizeof out, 1u, EVT_GRANT, "", RES_OK) == 0u);
    CHECK(proto_build_evt(out, sizeof out, 1u, EVT_GRANT, "U01", "OK\r") == 0u);
    CHECK(proto_build(out, sizeof out, "CMD$LIST") == 0u);
    /* too small output buffer: nothing partial is returned */
    char small[12];
    CHECK(proto_build(small, sizeof small, "CMD,LIST") == 0u);
    CHECK(small[0] == '\0');
    char exact[sizeof "$CMD,LIST*9B\r\n"];
    CHECK(proto_build(exact, sizeof exact, "CMD,LIST") == sizeof exact - 1u);
}

static void test_parse(void)
{
    proto_frame_t f;
    const char *ok = "$CMD,ADD,04A1B2C3,1234*0B\r\n";
    CHECK(proto_parse(ok, strlen(ok), &f) == PROTO_OK);
    CHECK(f.n_fields == 4u);
    CHECK_STREQ(f.field[0], "CMD");
    CHECK_STREQ(f.field[1], "ADD");
    CHECK_STREQ(f.field[2], "04A1B2C3");
    CHECK_STREQ(f.field[3], "1234");

    const char *lower = "$CMD,ADD,04A1B2C3,1234*0b";   /* A1: lower-case hex accepted */
    CHECK(proto_parse(lower, strlen(lower), &f) == PROTO_OK);

    const char *list = "$CMD,LIST*9B";
    CHECK(proto_parse(list, strlen(list), &f) == PROTO_OK);
    CHECK(f.n_fields == 2u);

    const char *bad_crc = "$EVT,123456,GRANT,U03,OK*5A";  /* proposal example */
    CHECK(proto_parse(bad_crc, strlen(bad_crc), &f) == PROTO_ERR_CRC);
    CHECK(f.crc_rx == 0x5Au && f.crc_calc == 0x05u);
    CHECK(f.n_fields == 5u);

    CHECK(proto_parse("CMD,LIST*9B", 11u, &f) == PROTO_ERR_NO_START);
    CHECK(proto_parse("$CMD,LIST", 9u, &f) == PROTO_ERR_NO_STAR);
    CHECK(proto_parse("$CMD,LIST*9", 11u, &f) == PROTO_ERR_NO_STAR);
    CHECK(proto_parse("$CMD,LIST*G1", 12u, &f) == PROTO_ERR_BAD_HEX);
    CHECK(proto_parse("$CMD,$LIST*9B", 13u, &f) == PROTO_ERR_BAD_CHAR);
    CHECK(proto_parse("", 0u, &f) == PROTO_ERR_NO_START);

    char longline[PROTO_MAX_LINE + 8u];
    memset(longline, 'A', sizeof longline);
    longline[0] = '$';
    longline[sizeof longline - 3u] = '*';
    longline[sizeof longline - 2u] = '0';
    longline[sizeof longline - 1u] = '0';
    CHECK(proto_parse(longline, sizeof longline, &f) == PROTO_ERR_TOO_LONG);

    char many[PROTO_MAX_LINE];
    char body[PROTO_MAX_LINE];
    size_t k = 0u;
    for (unsigned i = 0u; i < PROTO_MAX_FIELDS + 2u; i++) {
        body[k++] = 'X';
        body[k++] = ',';
    }
    body[k - 1u] = '\0';
    CHECK(proto_build(many, sizeof many, body) > 0u);
    CHECK(proto_parse(many, strlen(many), &f) == PROTO_ERR_TOO_MANY_FIELDS);
}

static void test_roundtrip(void)
{
    char out[PROTO_MAX_LINE];
    proto_frame_t f;
    const size_t n = proto_build_evt(out, sizeof out, 99u, EVT_DOOR, EVT_ID_NONE, RES_OPEN);
    CHECK(proto_parse(out, n, &f) == PROTO_OK);
    CHECK(f.n_fields == 5u);
    CHECK_STREQ(f.field[0], "EVT");
    CHECK_STREQ(f.field[1], "99");
    CHECK_STREQ(f.field[2], "DOOR");
    CHECK_STREQ(f.field[4], "OPEN");
}

static void test_helpers(void)
{
    char s[16];
    CHECK(proto_format_user(s, sizeof s, 3u) == 3u);
    CHECK_STREQ(s, "U03");
    CHECK(proto_format_user(s, sizeof s, 19u) == 3u);
    CHECK_STREQ(s, "U19");
    CHECK(proto_format_user(s, 3u, 1u) == 0u);

    const uint8_t uid[4] = { 0x9Au, 0x3Fu, 0x11u, 0x22u };
    CHECK(proto_format_uid2(s, sizeof s, uid, 4u) == 8u);
    CHECK_STREQ(s, "UID:9A3F");
    CHECK(proto_format_uid2(s, sizeof s, uid, 1u) == 0u);

    CHECK(proto_is_pin_like("1234"));
    CHECK(!proto_is_pin_like("123"));
    CHECK(!proto_is_pin_like("12345"));
    CHECK(!proto_is_pin_like("12a4"));
    CHECK(!proto_is_pin_like("U123"));

    CHECK(proto_format_u32(s, sizeof s, 0u) == 1u);
    CHECK_STREQ(s, "0");
    CHECK(proto_format_u32(s, sizeof s, 4294967295u) == 10u);
    CHECK_STREQ(s, "4294967295");
    CHECK(proto_format_u32(s, 5u, 123456u) == 0u);

    CHECK(proto_format_volts(s, sizeof s, 4420u) == 5u);
    CHECK_STREQ(s, "4.42V");
    CHECK(proto_format_volts(s, sizeof s, 4996u) > 0u);
    CHECK_STREQ(s, "5.00V");                      /* rounding carries into volts */
    CHECK(proto_format_volts(s, sizeof s, 4504u) > 0u);
    CHECK_STREQ(s, "4.50V");
    CHECK(proto_format_volts(s, sizeof s, 0u) > 0u);
    CHECK_STREQ(s, "0.00V");
    CHECK(!proto_is_pin_like(s));
    CHECK(proto_format_volts(s, 5u, 4420u) == 0u);

    CHECK_STREQ(proto_reset_cause_str(PORT_RESET_POR), "POR");
    CHECK_STREQ(proto_reset_cause_str(PORT_RESET_PIN), "PIN");
    CHECK_STREQ(proto_reset_cause_str(PORT_RESET_SFT), "SFT");
    CHECK_STREQ(proto_reset_cause_str(PORT_RESET_IWDG), "IWDG");
    CHECK_STREQ(proto_reset_cause_str(PORT_RESET_UNKNOWN), "UNK");
}

int main(void)
{
    RUN(test_crc8_vectors);
    RUN(test_build_matches_logger);
    RUN(test_build_evt);
    RUN(test_build_rejects);
    RUN(test_parse);
    RUN(test_roundtrip);
    RUN(test_helpers);
    return CHECK_DONE();
}
