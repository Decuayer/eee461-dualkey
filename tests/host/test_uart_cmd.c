/*
 * DualKey - test_uart_cmd.c
 * Origin: own.
 * Purpose: host tests for app/uart_cmd: every reply of protocol.md "Admin commands",
 *          error order, PIN never in a reply, master protection, full table, flash error.
 * Requirements: FR-9, FR-10, NFR-6 (HANG), NFR-8, T-10, T-11.
 */
#include <stdio.h>
#include <string.h>

#include "auth.h"
#include "check.h"
#include "fake_flash.h"
#include "protocol.h"
#include "uart_cmd.h"

static user_store_t s_us;
static char s_reply[PROTO_MAX_LINE];
static ucmd_result_t s_res;

/* Build "$<body>*CC" (no CR/LF, as the line assembler hands it over) and run it. */
static const char *run(const char *body, bool admin)
{
    char line[PROTO_MAX_LINE];
    const size_t n = proto_build(line, sizeof line, body);
    CHECK(n > 2u);
    memset(s_reply, 0, sizeof s_reply);
    const size_t r = ucmd_handle(line, n - 2u, false, admin, &s_us, 0x1234u,
                                 s_reply, sizeof s_reply, &s_res);
    CHECK(r > 0u && r == strlen(s_reply));
    return s_reply;
}

/* Expected full reply frame for a body. */
static const char *frame(const char *body)
{
    static char f[PROTO_MAX_LINE];
    CHECK(proto_build(f, sizeof f, body) > 0u);
    return f;
}

static void fresh(void)
{
    fake_flash_reset();
    (void)us_load(&s_us);
    uint8_t idx = 0u;
    const uint8_t master[4] = { 0x9Au, 0x3Fu, 0x01u, 0x02u };
    CHECK(us_add(&s_us, master, 4u, 0xAAAAAAAAu, 7u, true, &idx) == US_OK && idx == 0u);
}

static void test_parse_helpers(void)
{
    uint8_t u[7];
    uint8_t n = 0u;
    CHECK(ucmd_parse_uid("9a3F0102", u, &n) && n == 4u && u[0] == 0x9Au && u[3] == 0x02u);
    CHECK(ucmd_parse_uid("04112233445566", u, &n) && n == 7u && u[6] == 0x66u);
    CHECK(!ucmd_parse_uid("9A3F01", u, &n));
    CHECK(!ucmd_parse_uid("9A3F010G", u, &n));
    CHECK(!ucmd_parse_uid("9A3F01020304", u, &n));         /* 6 bytes: not a MIFARE size */
    uint8_t i = 0u;
    CHECK(ucmd_parse_index("0", &i) && i == 0u);
    CHECK(ucmd_parse_index("19", &i) && i == 19u);
    CHECK(ucmd_parse_index("U05", &i) && i == 5u);
    CHECK(!ucmd_parse_index("20", &i));
    CHECK(!ucmd_parse_index("U5", &i));
    CHECK(!ucmd_parse_index("", &i));
    CHECK(!ucmd_parse_index("1x", &i));
    CHECK(!ucmd_parse_index("U020", &i));
}

static void test_error_order(void)
{
    fresh();
    char out[PROTO_MAX_LINE];
    /* too long wins over everything */
    CHECK(ucmd_handle("$CMD,LIST*00", 12u, true, true, &s_us, 0u, out, sizeof out, &s_res) > 0u);
    CHECK_STREQ(out, frame("NAK,TOO_LONG"));
    /* bad CRC */
    CHECK(ucmd_handle("$CMD,LIST*00", 12u, false, true, &s_us, 0u, out, sizeof out, &s_res) > 0u);
    CHECK_STREQ(out, frame("NAK,CRC"));
    /* not a frame */
    CHECK(ucmd_handle("hello", 5u, false, true, &s_us, 0u, out, sizeof out, &s_res) > 0u);
    CHECK_STREQ(out, frame("NAK,SYNTAX"));
    /* well formed but not admin, even for unknown commands */
    CHECK_STREQ(run("CMD,LIST", false), frame("NAK,NOT_ADMIN"));
    CHECK_STREQ(run("CMD,ADD,11223344,1234", false), frame("NAK,NOT_ADMIN"));
    CHECK(us_count(&s_us) == 1u && s_res.action == UCMD_NONE);
    /* wrong type / unknown command in admin */
    CHECK_STREQ(run("EVT,1,BOOT,-,POR", true), frame("NAK,SYNTAX"));
    CHECK_STREQ(run("CMD,FORMAT", true), frame("NAK,SYNTAX"));
    CHECK_STREQ(run("CMD", true), frame("NAK,SYNTAX"));
}

static void test_add_list_del(void)
{
    fresh();
    CHECK_STREQ(run("CMD,LIST", true), frame("ACK,LIST,1,U00"));
    CHECK(s_res.action == UCMD_LISTED);
    CHECK_STREQ(run("CMD,ADD,11223344,1234", true), frame("ACK,ADD,U01"));
    CHECK(s_res.action == UCMD_ENROLLED && s_res.idx == 1u);
    /* PIN never echoed, stored only as a salted hash that verifies */
    CHECK(strstr(s_reply, "1234") == NULL);
    const user_rec_t *r = us_get(&s_us, 1u);
    CHECK(r != NULL && r->uid_len == 4u && r->uid[0] == 0x11u && (r->flags & US_FLAG_MASTER) == 0u);
    CHECK(auth_hash_equal(r->pin_hash, auth_pin_hash("1234", 4u, r->salt)));
    CHECK(!auth_hash_equal(r->pin_hash, auth_pin_hash("1235", 4u, r->salt)));
    CHECK_STREQ(run("CMD,ADD,04112233445566,0000", true), frame("ACK,ADD,U02"));
    CHECK_STREQ(run("CMD,ADD,11223344,9999", true), frame("NAK,DUP"));
    CHECK_STREQ(run("CMD,ADD,11223344,123", true), frame("NAK,SYNTAX"));
    CHECK_STREQ(run("CMD,ADD,11223344,12a4", true), frame("NAK,SYNTAX"));
    CHECK_STREQ(run("CMD,ADD,112233,1234", true), frame("NAK,SYNTAX"));
    CHECK_STREQ(run("CMD,ADD,55667788", true), frame("NAK,SYNTAX"));
    CHECK_STREQ(run("CMD,LIST", true), frame("ACK,LIST,3,U00,U01,U02"));
    CHECK_STREQ(run("CMD,DEL,U01", true), frame("ACK,DEL,U01"));
    CHECK(s_res.action == UCMD_DELETED && s_res.idx == 1u);
    CHECK_STREQ(run("CMD,DEL,1", true), frame("NAK,RANGE"));         /* already gone */
    CHECK_STREQ(run("CMD,DEL,0", true), frame("NAK,MASTER"));        /* keep admin access */
    CHECK_STREQ(run("CMD,DEL,20", true), frame("NAK,SYNTAX"));
    CHECK_STREQ(run("CMD,DEL", true), frame("NAK,SYNTAX"));
    CHECK_STREQ(run("CMD,LIST,X", true), frame("NAK,SYNTAX"));
    CHECK_STREQ(run("CMD,LIST", true), frame("ACK,LIST,2,U00,U02"));
    /* the free slot is reused */
    CHECK_STREQ(run("CMD,ADD,AABBCCDD,4321", true), frame("ACK,ADD,U01"));
    /* survives a reboot */
    user_store_t again;
    CHECK(us_load(&again) != US_LOAD_EMPTY && us_count(&again) == 3u);
}

static void test_full_and_longest_list(void)
{
    fresh();
    char body[40];
    for (unsigned i = 1u; i < CFG_MAX_USERS; i++) {
        (void)snprintf(body, sizeof body, "CMD,ADD,%08X,1111", 0x10000000u + i);
        char want[16];
        (void)snprintf(want, sizeof want, "ACK,ADD,U%02u", i);
        CHECK_STREQ(run(body, true), frame(want));
    }
    CHECK_STREQ(run("CMD,ADD,77777777,1111", true), frame("NAK,FULL"));
    const char *l = run("CMD,LIST", true);
    CHECK(strncmp(l, "$ACK,LIST,20,U00,U01,", 21u) == 0);
    CHECK(strlen(l) < PROTO_MAX_LINE);
}

static void test_flash_failure(void)
{
    fresh();
    g_flash_cut_after_hw = 3;                    /* power loss / program error mid-save */
    CHECK_STREQ(run("CMD,ADD,11223344,1234", true), frame("NAK,FLASH"));
    CHECK(s_res.action == UCMD_NONE && us_count(&s_us) == 1u);
    g_flash_cut_after_hw = -1;
}

static void test_hang(void)
{
    fresh();
    CHECK_STREQ(run("CMD,HANG", false), frame("NAK,NOT_ADMIN"));
    CHECK(s_res.action == UCMD_NONE);
    CHECK_STREQ(run("CMD,HANG", true), frame("ACK,HANG"));
    CHECK(s_res.action == UCMD_HANG);
    CHECK_STREQ(run("CMD,HANG,1", true), frame("NAK,SYNTAX"));
}

int main(void)
{
    RUN(test_parse_helpers);
    RUN(test_error_order);
    RUN(test_add_list_del);
    RUN(test_full_and_longest_list);
    RUN(test_flash_failure);
    RUN(test_hang);
    return CHECK_DONE();
}
