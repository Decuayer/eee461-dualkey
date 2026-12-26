/*
 * DualKey - test_iso14443a.c
 * Origin: own.
 * Purpose: host tests for CRC_A, the UID read sequence (4/7/10-byte UIDs, errors),
 *          HLTA behaviour and the 2 s same-card filter, against a simulated card.
 * Requirements: FR-1, T-1.
 */
#include <string.h>

#include "card_dedup.h"
#include "check.h"
#include "fake_pcd.h"
#include "iso14443a.h"
#include "protocol.h"

static void card(const uint8_t *uid, uint8_t len, uint8_t sak)
{
    memset(&g_card, 0, sizeof g_card);
    g_card.present = true;
    memcpy(g_card.uid, uid, len);
    g_card.uid_len = len;
    g_card.sak_final = sak;
    fake_pcd_reset();
}

static void test_crc_a(void)
{
    CHECK(iso14443a_crc((const uint8_t *)"123456789", 9u) == 0xBF05u);   /* catalogue */
    const uint8_t hlta[2] = { 0x50, 0x00 };
    CHECK(iso14443a_crc(hlta, 2u) == 0xCD57u);    /* HLTA frame 50 00 57 CD (14443-3) */
    CHECK(iso14443a_crc(NULL, 0u) == 0x6363u);
}

static void test_uid4(void)
{
    const uint8_t u[4] = { 0x01, 0x02, 0x03, 0x04 };        /* Wokwi "Blue Card" */
    card(u, 4u, 0x08u);
    picc_uid_t uid;
    CHECK(picc_read_uid(&uid) == PICC_OK);
    CHECK(uid.len == 4u && memcmp(uid.b, u, 4u) == 0 && uid.sak == 0x08u);
    CHECK(fake_pcd_frames() == 3u);                          /* REQA, AC, SELECT */
    CHECK(!fake_pcd_bad_select_seen());
}

static void test_uid7(void)
{
    const uint8_t u[7] = { 0x04, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66 };   /* Ultralight */
    card(u, 7u, 0x00u);
    picc_uid_t uid;
    CHECK(picc_read_uid(&uid) == PICC_OK);
    CHECK(uid.len == 7u && memcmp(uid.b, u, 7u) == 0 && uid.sak == 0x00u);
    CHECK(fake_pcd_frames() == 5u);
}

static void test_uid10(void)
{
    const uint8_t u[10] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 };
    card(u, 10u, 0x20u);
    picc_uid_t uid;
    CHECK(picc_read_uid(&uid) == PICC_OK);
    CHECK(uid.len == 10u && memcmp(uid.b, u, 10u) == 0);
}

static void test_uid_starting_with_ct_value(void)
{
    /* a single-size UID may itself start with 0x88: SAK, not the byte, decides */
    const uint8_t u[4] = { 0x88, 0x10, 0x20, 0x30 };
    card(u, 4u, 0x08u);
    picc_uid_t uid;
    CHECK(picc_read_uid(&uid) == PICC_OK);
    CHECK(uid.len == 4u && uid.b[0] == 0x88u);
}

static void test_errors(void)
{
    const uint8_t u[4] = { 0xDE, 0xAD, 0xBE, 0xEF };
    picc_uid_t uid;

    card(u, 4u, 0x08u);
    g_card.present = false;
    CHECK(picc_read_uid(&uid) == PICC_NO_CARD);
    CHECK(uid.len == 0u);

    card(u, 4u, 0x08u);
    g_card.bad_bcc = true;
    CHECK(picc_read_uid(&uid) == PICC_ERR_BCC);

    card(u, 4u, 0x08u);
    g_card.bad_sak_crc = true;
    CHECK(picc_read_uid(&uid) == PICC_ERR_CRC);

    card(u, 4u, 0x08u);
    g_card.collide = true;
    CHECK(picc_read_uid(&uid) == PICC_COLLISION);

    card(u, 4u, 0x08u);
    g_card.bus_error = true;
    CHECK(picc_read_uid(&uid) == PICC_ERR_PROTO);
}

static void test_halt(void)
{
    const uint8_t u[4] = { 0x11, 0x22, 0x33, 0x44 };
    card(u, 4u, 0x08u);
    picc_uid_t uid;
    CHECK(picc_read_uid(&uid) == PICC_OK);
    picc_halt();
    CHECK(fake_pcd_halted());                     /* HLTA CRC accepted by the card */
    CHECK(picc_read_uid(&uid) == PICC_NO_CARD);   /* resting card is not read again */
    fake_pcd_reset();                             /* card taken away and back */
    CHECK(picc_read_uid(&uid) == PICC_OK);
}

static void test_dedup(void)
{
    card_dedup_t d;
    memset(&d, 0, sizeof d);
    picc_uid_t a = { 4u, { 1, 2, 3, 4 }, 0x08u };
    picc_uid_t b = { 4u, { 1, 2, 3, 5 }, 0x08u };
    picc_uid_t a7 = { 7u, { 1, 2, 3, 4, 9, 9, 9 }, 0x00u };
    CHECK(card_dedup_accept(&d, &a, 1000u, 2000u));
    CHECK(!card_dedup_accept(&d, &a, 2999u, 2000u));   /* 1.999 s later */
    CHECK(!card_dedup_accept(&d, &a, 4998u, 2000u));   /* window slides */
    CHECK(card_dedup_accept(&d, &a, 6998u, 2000u));    /* 2.000 s since last read */
    CHECK(card_dedup_accept(&d, &b, 6999u, 2000u));    /* other card: at once */
    CHECK(card_dedup_accept(&d, &a7, 7000u, 2000u));   /* same prefix, longer UID */
    card_dedup_t w;
    memset(&w, 0, sizeof w);
    CHECK(card_dedup_accept(&w, &a, 0xFFFFFF00u, 2000u));
    CHECK(!card_dedup_accept(&w, &a, 0x00000100u, 2000u));   /* 512 ms across wrap */
}

static void test_uid_id_format(void)
{
    char s[16];
    const uint8_t u[4] = { 0x9A, 0x3F, 0x01, 0x02 };
    CHECK(proto_format_uid2(s, sizeof s, u, 4u) == 8u);
    CHECK(strcmp(s, "UID:9A3F") == 0);
    const uint8_t v[7] = { 0x04, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66 };
    CHECK(proto_format_uid2(s, sizeof s, v, 7u) == 8u);
    CHECK(strcmp(s, "UID:0411") == 0);
    CHECK(!proto_is_pin_like(s));                       /* prefixed: never bare digits */
    CHECK(proto_format_uid2(s, 8u, u, 4u) == 0u);     /* no room for NUL */
    CHECK(proto_format_uid2(s, sizeof s, u, 1u) == 0u);
}

int main(void)
{
    RUN(test_crc_a);
    RUN(test_uid4);
    RUN(test_uid7);
    RUN(test_uid10);
    RUN(test_uid_starting_with_ct_value);
    RUN(test_errors);
    RUN(test_halt);
    RUN(test_dedup);
    RUN(test_uid_id_format);
    return CHECK_DONE();
}
