/*
 * DualKey - fake_pcd.c
 * Origin: own.
 * Purpose: card simulator (ISO/IEC 14443-3 type A state machine subset: IDLE ->
 *          READY -> ACTIVE -> HALT) implementing port_pcd_transceive for host tests.
 */
#include "fake_pcd.h"

#include <string.h>

#include "iso14443a.h"
#include "port_pcd.h"

fake_card_t g_card;

typedef enum { ST_IDLE, ST_READY, ST_ACTIVE, ST_HALT } card_state_t;
static card_state_t s_state;
static uint8_t s_level;
static unsigned s_frames;
static bool s_bad_select;

void fake_pcd_reset(void)
{
    s_state = ST_IDLE;
    s_level = 0u;
    s_frames = 0u;
    s_bad_select = false;
}

unsigned fake_pcd_frames(void) { return s_frames; }
bool fake_pcd_halted(void) { return s_state == ST_HALT; }
bool fake_pcd_bad_select_seen(void) { return s_bad_select; }

static uint8_t levels(void)
{
    return (g_card.uid_len == 4u) ? 1u : ((g_card.uid_len == 7u) ? 2u : 3u);
}

/* 4 bytes the card shows at cascade level lv, + BCC */
static void level_bytes(uint8_t lv, uint8_t out[5])
{
    const bool last = (lv + 1u) == levels();
    if (last) {
        memcpy(out, &g_card.uid[3u * lv], 4u);
    } else {
        out[0] = 0x88u;
        memcpy(&out[1], &g_card.uid[3u * lv], 3u);
    }
    out[4] = (uint8_t)(out[0] ^ out[1] ^ out[2] ^ out[3]);
    if (last && g_card.bad_bcc) {
        out[4] ^= 0x01u;
    }
}

pcd_status_t port_pcd_transceive(const uint8_t *tx, uint8_t tx_len, uint8_t tx_last_bits,
                                 uint8_t *rx, uint8_t rx_cap, uint8_t *rx_len)
{
    s_frames++;
    *rx_len = 0u;
    if (!g_card.present) {
        return PCD_TIMEOUT;
    }
    if ((tx_len == 1u) && (tx[0] == 0x26u) && (tx_last_bits == 7u)) {          /* REQA */
        if (g_card.bus_error) {
            return PCD_ERROR;
        }
        if (s_state != ST_IDLE) {
            return PCD_TIMEOUT;                    /* HALT / ACTIVE cards ignore REQA */
        }
        s_state = ST_READY;
        s_level = 0u;
        rx[0] = (g_card.uid_len == 4u) ? 0x04u : 0x44u;   /* ATQA */
        rx[1] = 0x00u;
        *rx_len = 2u;
        return PCD_OK;
    }
    if ((tx_len == 4u) && (tx[0] == 0x50u)) {                                   /* HLTA */
        const uint16_t c = iso14443a_crc(tx, 2u);
        if ((tx[2] == (uint8_t)c) && (tx[3] == (uint8_t)(c >> 8))) {
            s_state = ST_HALT;
        }
        return PCD_TIMEOUT;                        /* a card never answers HLTA */
    }
    if (s_state != ST_READY) {
        return PCD_TIMEOUT;
    }
    const uint8_t sel = (uint8_t)(0x93u + 2u * s_level);
    if ((tx_len == 2u) && (tx[0] == sel) && (tx[1] == 0x20u)) {               /* anticoll */
        if (g_card.collide) {
            return PCD_COLLISION;
        }
        uint8_t b[5];
        level_bytes(s_level, b);
        const uint8_t n = (rx_cap < 5u) ? rx_cap : 5u;
        memcpy(rx, b, n);
        *rx_len = n;
        return PCD_OK;
    }
    if ((tx_len == 9u) && (tx[0] == sel) && (tx[1] == 0x70u)) {               /* SELECT */
        const uint16_t c = iso14443a_crc(tx, 7u);
        uint8_t b[5];
        level_bytes(s_level, b);
        b[4] = (uint8_t)(b[0] ^ b[1] ^ b[2] ^ b[3]);                           /* true BCC */
        if ((tx[7] != (uint8_t)c) || (tx[8] != (uint8_t)(c >> 8))) {
            s_bad_select = true;
            return PCD_TIMEOUT;                    /* wrong CRC: card stays silent */
        }
        if (memcmp(&tx[2], b, 5u) != 0) {
            return PCD_TIMEOUT;                    /* not our UID */
        }
        const bool last = (s_level + 1u) == levels();
        uint8_t sak = last ? g_card.sak_final : 0x04u;
        const uint16_t cs = iso14443a_crc(&sak, 1u);
        rx[0] = sak;
        rx[1] = (uint8_t)cs;
        rx[2] = (uint8_t)(cs >> 8);
        if (last && g_card.bad_sak_crc) {
            rx[2] ^= 0x10u;
        }
        *rx_len = 3u;
        if (last) {
            s_state = ST_ACTIVE;
        } else {
            s_level++;
        }
        return PCD_OK;
    }
    return PCD_ERROR;
}
