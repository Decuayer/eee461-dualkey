/*
 * DualKey - protocol.h
 * Origin: own.
 * Purpose: UART frame layer (proposal 7.5): CRC-8/SMBUS, frame building and parsing.
 *          Must stay bit-compatible with tools/logger/dualkey_protocol.py.
 * Requirements: FR-10 (CRC-8 per frame), NFR-8 (no PIN-like field), T-11, T-21.
 *
 * Frame: '$' <body> '*' <CC> "\r\n"; CC = CRC-8 (poly 0x07, init 0x00, no
 * reflection, no xorout) over the body bytes strictly between '$' and '*',
 * sent as two upper-case hex digits. crc8("123456789") == 0xF4.
 */
#ifndef DUALKEY_PROTOCOL_H
#define DUALKEY_PROTOCOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "port_reset.h"

#define PROTO_MAX_LINE   128u /* longest frame incl. $, *CC, CR, LF, NUL (LIST of 20 = 98) */
#define PROTO_MAX_FIELDS 24u  /* type + fields (LIST reply: ACK,LIST,n + 20 ids) */

typedef enum {
    PROTO_OK = 0,
    PROTO_ERR_NO_START,       /* line does not begin with '$'              */
    PROTO_ERR_NO_STAR,        /* no '*' or not exactly two chars after it  */
    PROTO_ERR_BAD_HEX,        /* CRC digits are not hex                    */
    PROTO_ERR_CRC,            /* CRC mismatch                              */
    PROTO_ERR_TOO_LONG,       /* body does not fit the parse buffer        */
    PROTO_ERR_TOO_MANY_FIELDS,
    PROTO_ERR_BAD_CHAR        /* '$' or a non-printable byte inside body   */
} proto_status_t;

typedef struct {
    char        buf[PROTO_MAX_LINE];        /* copy of the body, ',' -> '\0'   */
    const char *field[PROTO_MAX_FIELDS];    /* field[0] is the type, e.g. CMD  */
    uint8_t     n_fields;                   /* including the type              */
    uint8_t     crc_rx;
    uint8_t     crc_calc;
} proto_frame_t;

/* CRC-8/SMBUS over len bytes, starting from init (0x00 for a new frame). */
uint8_t proto_crc8(const uint8_t *data, size_t len, uint8_t init);

/* Wrap body as "$<body>*CC\r\n" (NUL-terminated). Returns the frame length
 * without the NUL, or 0 if it does not fit or the body contains '$', '*',
 * CR or LF. */
size_t proto_build(char *out, size_t cap, const char *body);

/* Build "$EVT,<t_ms>,<code>,<id>,<result>*CC\r\n". Returns 0 (nothing built)
 * if a field is empty, contains ',', '$', '*', CR/LF, or if id/result is a
 * bare 4-digit number (NFR-8 guard: that would look like a leaked PIN). */
size_t proto_build_evt(char *out, size_t cap, uint32_t t_ms,
                       const char *code, const char *id, const char *result);

/* Parse one received line (trailing CR/LF/spaces are ignored). CRC hex digits
 * are accepted in either case (logger assumption A1). On PROTO_OK the fields
 * point into f->buf. On PROTO_ERR_CRC the fields are still split so the caller
 * can NAK precisely. */
proto_status_t proto_parse(const char *line, size_t len, proto_frame_t *f);

/* True if s is exactly four ASCII digits (the logger's T-21 PIN-leak rule). */
bool proto_is_pin_like(const char *s);

/* Format user index as "U00".."U99" into out (cap >= 4). Returns length or 0. */
size_t proto_format_user(char *out, size_t cap, uint8_t idx);

/* Format an unknown-card id "UID:XXXX" from the first two UID bytes (cap >= 9). */
size_t proto_format_uid2(char *out, size_t cap, const uint8_t *uid, uint8_t uid_len);

/* Decimal text of v (cap >= 11). Returns length or 0. */
size_t proto_format_u32(char *out, size_t cap, uint32_t v);

/* Supply voltage as "4.42V" from millivolts, rounded to 10 mV (cap >= 8).
 * Never a bare 4-digit number (NFR-8). Returns length or 0. */
size_t proto_format_volts(char *out, size_t cap, uint32_t mv);

/* BOOT result string for a reset cause. */
const char *proto_reset_cause_str(port_reset_cause_t cause);

#endif /* DUALKEY_PROTOCOL_H */
