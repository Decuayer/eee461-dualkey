/*
 * DualKey - uart_cmd.c
 * Origin: own.
 * Purpose: admin command parser/executor for USART1 (see uart_cmd.h).
 * Requirements: FR-9, FR-10, NFR-6 (T-19), NFR-8.
 */
#include "uart_cmd.h"

#include <string.h>

#include "auth.h"
#include "config.h"
#include "protocol.h"
#include "protocol_codes.h"

static size_t reply_body(char *reply, size_t cap, const char *body)
{
    return proto_build(reply, cap, body);
}

static size_t nak(char *reply, size_t cap, const char *err)
{
    char body[24];
    size_t k = 0u;
    const char *parts[3] = { REPLY_NAK, ",", err };
    for (unsigned i = 0u; i < 3u; i++) {
        const size_t n = strlen(parts[i]);
        if (k + n >= sizeof body) {
            return 0u;
        }
        memcpy(&body[k], parts[i], n);
        k += n;
    }
    body[k] = '\0';
    return reply_body(reply, cap, body);
}

/* "ACK,<cmd>,Uxx" */
static size_t ack_user(char *reply, size_t cap, const char *cmd, uint8_t idx)
{
    char body[24];
    size_t k = 0u;
    const size_t a = strlen(REPLY_ACK);
    const size_t c = strlen(cmd);
    memcpy(&body[k], REPLY_ACK, a);
    k += a;
    body[k++] = ',';
    memcpy(&body[k], cmd, c);
    k += c;
    body[k++] = ',';
    k += proto_format_user(&body[k], sizeof body - k, idx);
    body[k] = '\0';
    return reply_body(reply, cap, body);
}

static int hex_val(char c)
{
    if ((c >= '0') && (c <= '9')) {
        return c - '0';
    }
    if ((c >= 'A') && (c <= 'F')) {
        return c - 'A' + 10;
    }
    if ((c >= 'a') && (c <= 'f')) {
        return c - 'a' + 10;
    }
    return -1;
}

bool ucmd_parse_uid(const char *hex, uint8_t *uid, uint8_t *uid_len)
{
    const size_t n = strlen(hex);
    if ((n != 8u) && (n != 14u)) {
        return false;
    }
    for (size_t i = 0u; i < n; i += 2u) {
        const int hi = hex_val(hex[i]);
        const int lo = hex_val(hex[i + 1u]);
        if ((hi < 0) || (lo < 0)) {
            return false;
        }
        uid[i / 2u] = (uint8_t)((hi << 4) | lo);
    }
    *uid_len = (uint8_t)(n / 2u);
    return true;
}

bool ucmd_parse_index(const char *s, uint8_t *idx)
{
    if ((s[0] == 'U') || (s[0] == 'u')) {
        if (strlen(s) != 3u) {                  /* U + exactly 2 digits */
            return false;
        }
        s++;
    }
    const size_t n = strlen(s);
    if ((n == 0u) || (n > 2u)) {
        return false;
    }
    unsigned v = 0u;
    for (size_t i = 0u; i < n; i++) {
        if ((s[i] < '0') || (s[i] > '9')) {
            return false;
        }
        v = v * 10u + (unsigned)(s[i] - '0');
    }
    if (v >= CFG_MAX_USERS) {
        return false;
    }
    *idx = (uint8_t)v;
    return true;
}

static size_t do_add(const proto_frame_t *f, user_store_t *us, uint32_t entropy,
                     char *reply, size_t cap, ucmd_result_t *res)
{
    uint8_t uid[US_UID_MAX];
    uint8_t uid_len = 0u;
    if ((f->n_fields != 4u) || !ucmd_parse_uid(f->field[2], uid, &uid_len) ||
        !auth_pin_format_ok(f->field[3], strlen(f->field[3]))) {
        return nak(reply, cap, NAK_SYNTAX);
    }
    const uint16_t salt = auth_make_salt(entropy);
    const uint32_t h = auth_pin_hash(f->field[3], CFG_PIN_DIGITS, salt);
    uint8_t idx = 0u;
    switch (us_add(us, uid, uid_len, h, salt, false, &idx)) {
    case US_OK:
        res->action = UCMD_ENROLLED;
        res->idx = idx;
        return ack_user(reply, cap, CMD_ADD, idx);
    case US_ERR_FULL:
        return nak(reply, cap, NAK_FULL);
    case US_ERR_DUP:
        return nak(reply, cap, NAK_DUP);
    case US_ERR_FLASH:
        return nak(reply, cap, NAK_FLASH);
    case US_ERR_RANGE:
    default:
        return nak(reply, cap, NAK_SYNTAX);
    }
}

static size_t do_del(const proto_frame_t *f, user_store_t *us,
                     char *reply, size_t cap, ucmd_result_t *res)
{
    uint8_t idx = 0u;
    if ((f->n_fields != 3u) || !ucmd_parse_index(f->field[2], &idx)) {
        return nak(reply, cap, NAK_SYNTAX);
    }
    if (!us_used(us, idx)) {
        return nak(reply, cap, NAK_RANGE);
    }
    if (us_is_master(us, idx)) {
        return nak(reply, cap, NAK_MASTER);
    }
    switch (us_delete(us, idx)) {
    case US_OK:
        res->action = UCMD_DELETED;
        res->idx = idx;
        return ack_user(reply, cap, CMD_DEL, idx);
    case US_ERR_FLASH:
        return nak(reply, cap, NAK_FLASH);
    default:
        return nak(reply, cap, NAK_RANGE);
    }
}

static size_t do_list(const proto_frame_t *f, const user_store_t *us,
                      char *reply, size_t cap, ucmd_result_t *res)
{
    if (f->n_fields != 2u) {
        return nak(reply, cap, NAK_SYNTAX);
    }
    char body[PROTO_MAX_LINE];
    size_t k = 0u;
    const char head[] = REPLY_ACK "," CMD_LIST ",";
    memcpy(body, head, sizeof head - 1u);
    k = sizeof head - 1u;
    k += proto_format_u32(&body[k], sizeof body - k, us_count(us));
    for (uint8_t i = 0u; i < CFG_MAX_USERS; i++) {
        if (us_used(us, i)) {
            body[k++] = ',';
            k += proto_format_user(&body[k], sizeof body - k, i);
        }
    }
    body[k] = '\0';
    res->action = UCMD_LISTED;
    return reply_body(reply, cap, body);
}

size_t ucmd_handle(const char *line, size_t len, bool too_long, bool admin,
                   user_store_t *us, uint32_t entropy,
                   char *reply, size_t cap, ucmd_result_t *res)
{
    res->action = UCMD_NONE;
    res->idx = 0u;
    if (too_long) {
        return nak(reply, cap, NAK_TOO_LONG);
    }
    proto_frame_t f;
    const proto_status_t st = proto_parse(line, len, &f);
    size_t n;
    if (st == PROTO_ERR_CRC) {
        n = nak(reply, cap, NAK_CRC);
    } else if ((st != PROTO_OK) || (f.n_fields < 2u) || (strcmp(f.field[0], CMD_TYPE) != 0)) {
        n = nak(reply, cap, NAK_SYNTAX);
    } else if (!admin) {
        n = nak(reply, cap, NAK_NOT_ADMIN);
    } else if (strcmp(f.field[1], CMD_ADD) == 0) {
        n = do_add(&f, us, entropy, reply, cap, res);
    } else if (strcmp(f.field[1], CMD_DEL) == 0) {
        n = do_del(&f, us, reply, cap, res);
    } else if (strcmp(f.field[1], CMD_LIST) == 0) {
        n = do_list(&f, us, reply, cap, res);
    } else if ((strcmp(f.field[1], CMD_HANG) == 0) && (f.n_fields == 2u)) {
        res->action = UCMD_HANG;
        n = reply_body(reply, cap, REPLY_ACK "," CMD_HANG);
    } else {
        n = nak(reply, cap, NAK_SYNTAX);
    }
    auth_wipe(&f, sizeof f);                /* the ADD PIN lived in f.buf (NFR-8) */
    return n;
}
