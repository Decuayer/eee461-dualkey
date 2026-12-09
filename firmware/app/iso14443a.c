/*
 * DualKey - iso14443a.c
 * Origin: own.
 * Purpose: ISO/IEC 14443A UID read, see iso14443a.h.
 * Requirements: FR-1, T-1.
 *
 * Cascade level n (n = 0, 1, 2) uses SEL = 0x93, 0x95, 0x97.
 * Anticollision: SEL, NVB 0x20 -> card sends 4 UID bytes + BCC (XOR of the 4).
 * SELECT:        SEL, NVB 0x70, the 5 bytes, CRC_A -> SAK + CRC_A.
 * SAK bit 2 (0x04) set = UID not complete: the 4 bytes were CT (0x88) + 3 UID bytes,
 * continue with the next level. 4-byte UID = 1 level, 7 = 2, 10 = 3.
 * A collision is reported, not resolved (one card is presented at a time; the
 * proposal's "anticollision (cascade 1/2)" means the cascade procedure).
 */
#include "iso14443a.h"

#include "port_pcd.h"

#define PICC_REQA    0x26u
#define PICC_HLTA    0x50u
#define PICC_SEL_CL1 0x93u
#define PICC_NVB_AC  0x20u    /* anticollision: 2 bytes sent, 0 UID bits known */
#define PICC_NVB_SEL 0x70u    /* select: 7 bytes sent */
#define PICC_CT      0x88u    /* cascade tag */
#define SAK_CASCADE  0x04u

uint16_t iso14443a_crc(const uint8_t *data, size_t len)
{
    uint32_t crc = 0x6363u;
    for (size_t i = 0u; i < len; i++) {
        crc ^= data[i];
        for (unsigned b = 0u; b < 8u; b++) {
            crc = ((crc & 1u) != 0u) ? ((crc >> 1) ^ 0x8408u) : (crc >> 1);
        }
    }
    return (uint16_t)crc;
}

static picc_status_t map(pcd_status_t st)
{
    switch (st) {
    case PCD_OK:        return PICC_OK;
    case PCD_TIMEOUT:   return PICC_NO_CARD;
    case PCD_COLLISION: return PICC_COLLISION;
    default:            return PICC_ERR_PROTO;
    }
}

picc_status_t picc_read_uid(picc_uid_t *uid)
{
    uint8_t rx[5];
    uint8_t n = 0u;
    const uint8_t reqa = PICC_REQA;

    uid->len = 0u;
    uid->sak = 0u;
    picc_status_t st = map(port_pcd_transceive(&reqa, 1u, 7u, rx, 2u, &n));   /* ATQA */
    if (st != PICC_OK) {
        return st;
    }
    if (n != 2u) {
        return PICC_ERR_PROTO;
    }

    for (uint8_t level = 0u; level < 3u; level++) {
        const uint8_t sel = (uint8_t)(PICC_SEL_CL1 + 2u * level);
        const uint8_t ac[2] = { sel, PICC_NVB_AC };
        st = map(port_pcd_transceive(ac, 2u, 0u, rx, 5u, &n));
        if (st != PICC_OK) {
            return st;
        }
        if (n != 5u) {
            return PICC_ERR_PROTO;
        }
        if ((uint8_t)(rx[0] ^ rx[1] ^ rx[2] ^ rx[3]) != rx[4]) {
            return PICC_ERR_BCC;
        }

        uint8_t cmd[9] = { sel, PICC_NVB_SEL, rx[0], rx[1], rx[2], rx[3], rx[4], 0u, 0u };
        const uint16_t c = iso14443a_crc(cmd, 7u);
        cmd[7] = (uint8_t)(c & 0xFFu);
        cmd[8] = (uint8_t)(c >> 8);
        uint8_t sak[3];
        st = map(port_pcd_transceive(cmd, 9u, 0u, sak, 3u, &n));
        if (st != PICC_OK) {
            return st;
        }
        if (n != 3u) {
            return PICC_ERR_PROTO;
        }
        const uint16_t cs = iso14443a_crc(sak, 1u);
        if ((sak[1] != (uint8_t)(cs & 0xFFu)) || (sak[2] != (uint8_t)(cs >> 8))) {
            return PICC_ERR_CRC;
        }

        if ((sak[0] & SAK_CASCADE) != 0u) {
            if ((rx[0] != PICC_CT) || (level == 2u)) {
                return PICC_ERR_PROTO;
            }
            for (uint8_t i = 1u; i < 4u; i++) {
                uid->b[uid->len++] = rx[i];
            }
        } else {
            for (uint8_t i = 0u; i < 4u; i++) {
                uid->b[uid->len++] = rx[i];
            }
            uid->sak = sak[0];
            return PICC_OK;
        }
    }
    return PICC_ERR_PROTO;   /* not reachable: level 2 never cascades */
}

void picc_halt(void)
{
    uint8_t cmd[4] = { PICC_HLTA, 0x00u, 0u, 0u };
    const uint16_t c = iso14443a_crc(cmd, 2u);
    cmd[2] = (uint8_t)(c & 0xFFu);
    cmd[3] = (uint8_t)(c >> 8);
    uint8_t rx[1];
    uint8_t n = 0u;
    (void)port_pcd_transceive(cmd, 4u, 0u, rx, 1u, &n);   /* timeout = success */
}
