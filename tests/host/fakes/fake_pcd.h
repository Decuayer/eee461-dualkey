/*
 * DualKey - fake_pcd.h
 * Origin: own.
 * Purpose: simulated ISO/IEC 14443A card behind port_pcd.h for host tests.
 */
#ifndef DUALKEY_FAKE_PCD_H
#define DUALKEY_FAKE_PCD_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    bool    present;
    uint8_t uid[10];
    uint8_t uid_len;           /* 4, 7 or 10 */
    uint8_t sak_final;         /* 0x08 Classic 1K, 0x00 Ultralight */
    bool    bad_bcc;           /* corrupt BCC on the last level */
    bool    bad_sak_crc;       /* corrupt CRC_A of the final SAK */
    bool    collide;           /* report a collision on anticollision */
    bool    bus_error;         /* reader reports a protocol error on REQA */
} fake_card_t;

extern fake_card_t g_card;

void     fake_pcd_reset(void);       /* card removed + re-inserted: state IDLE */
unsigned fake_pcd_frames(void);      /* transceive calls since reset */
bool     fake_pcd_halted(void);
bool     fake_pcd_bad_select_seen(void);   /* a SELECT with a wrong CRC_A arrived */

#endif /* DUALKEY_FAKE_PCD_H */
