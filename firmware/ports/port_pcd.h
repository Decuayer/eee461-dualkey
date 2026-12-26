/*
 * DualKey - port_pcd.h
 * Origin: own.
 * Purpose: one ISO/IEC 14443A frame exchange with the reader (PCD). Target:
 *          devices/mfrc522.c; host: tests/host/fakes/fake_pcd.c (simulated card).
 * Requirements: FR-1, T-1.
 */
#ifndef DUALKEY_PORT_PCD_H
#define DUALKEY_PORT_PCD_H

#include <stdint.h>

typedef enum {
    PCD_OK = 0,
    PCD_TIMEOUT,     /* no answer within the reader timeout (5 ms): no card */
    PCD_COLLISION,   /* bit collision: more than one card answered */
    PCD_ERROR,       /* parity / protocol / buffer error, or bus failure */
} pcd_status_t;

/* Send tx_len bytes (the last one has tx_last_bits valid bits, 0 = all 8), wait for
 * the answer and copy at most rx_cap bytes into rx; *rx_len = bytes received. */
pcd_status_t port_pcd_transceive(const uint8_t *tx, uint8_t tx_len, uint8_t tx_last_bits,
                                 uint8_t *rx, uint8_t rx_cap, uint8_t *rx_len);

#endif /* DUALKEY_PORT_PCD_H */
