/*
 * DualKey - protocol.c
 * Origin: own.
 * Purpose: CRC-8/SMBUS, UART frame build/parse (proposal 7.5). No printf, no
 *          dynamic memory, bounded loops only. Host-tested in tests/host.
 * Requirements: FR-10, NFR-8; tests T-11, T-21.
 */
#include "protocol.h"
#include "protocol_codes.h"

static const char HEX_UC[16] = { '0', '1', '2', '3', '4', '5', '6', '7',
                                 '8', '9', 'A', 'B', 'C', 'D', 'E', 'F' };

uint8_t proto_crc8(const uint8_t *data, size_t len, uint8_t init)
{
    /* Work in uint32_t, mask to 8 bits: no narrowing inside the loop, so every
     * GCC/clang version is quiet under -Wconversion (GCC 13 flagged ?: on uint8_t). */
    uint32_t crc = init;
    for (size_t i = 0u; i < len; i++) {
        crc ^= data[i];
        for (unsigned b = 0u; b < 8u; b++) {
            crc = ((crc & 0x80u) != 0u) ? ((crc << 1) ^ 0x07u) : (crc << 1);
            crc &= 0xFFu;
        }
    }
    return (uint8_t)crc;
}

/* ---- small bounded string helpers --------------------------------------- */

typedef struct {
    char  *p;
    size_t cap;   /* total capacity including the NUL */
    size_t len;
    bool   ok;
} sbuf_t;

static void sb_putc(sbuf_t *sb, char c)
{
    if (sb->ok && (sb->len + 1u) < sb->cap) {
        sb->p[sb->len] = c;
        sb->len++;
    } else {
        sb->ok = false;
    }
}

static void sb_puts(sbuf_t *sb, const char *s)
{
    while (*s != '\0') {
        sb_putc(sb, *s);
        s++;
    }
}

static void sb_put_u32(sbuf_t *sb, uint32_t v)
{
    char tmp[10];
    uint8_t n = 0u;
    do {
        tmp[n] = (char)('0' + (char)(v % 10u));
        n++;
        v /= 10u;
    } while ((v != 0u) && (n < (uint8_t)sizeof tmp));
    while (n > 0u) {
        n--;
        sb_putc(sb, tmp[n]);
    }
}

static bool field_is_safe(const char *s)
{
    if ((s == NULL) || (*s == '\0')) {
        return false;
    }
    for (; *s != '\0'; s++) {
        const char c = *s;
        if ((c == ',') || (c == '$') || (c == '*') || (c < 0x20) || (c > 0x7E)) {
            return false;
        }
    }
    return true;
}

/* Close a frame whose body is sb->p[1 .. len-1]: append "*CC\r\n". */
static size_t finish_frame(sbuf_t *sb)
{
    if (!sb->ok) {
        return 0u;
    }
    const uint8_t crc = proto_crc8((const uint8_t *)&sb->p[1], sb->len - 1u, 0u);
    sb_putc(sb, '*');
    sb_putc(sb, HEX_UC[(crc >> 4) & 0x0Fu]);
    sb_putc(sb, HEX_UC[crc & 0x0Fu]);
    sb_putc(sb, '\r');
    sb_putc(sb, '\n');
    if (!sb->ok) {
        return 0u;
    }
    sb->p[sb->len] = '\0';
    return sb->len;
}

size_t proto_build(char *out, size_t cap, const char *body)
{
    if ((out == NULL) || (cap == 0u) || (body == NULL)) {
        return 0u;
    }
    for (const char *s = body; *s != '\0'; s++) {
        if ((*s == '$') || (*s == '*') || (*s == '\r') || (*s == '\n')) {
            out[0] = '\0';
            return 0u;
        }
    }
    sbuf_t sb = { out, cap, 0u, true };
    sb_putc(&sb, '$');
    sb_puts(&sb, body);
    const size_t n = finish_frame(&sb);
    if (n == 0u) {
        out[0] = '\0';
    }
    return n;
}

bool proto_is_pin_like(const char *s)
{
    if (s == NULL) {
        return false;
    }
    for (uint8_t i = 0u; i < 4u; i++) {
        if ((s[i] < '0') || (s[i] > '9')) {
            return false;
        }
    }
    return s[4] == '\0';
}

size_t proto_build_evt(char *out, size_t cap, uint32_t t_ms,
                       const char *code, const char *id, const char *result)
{
    if ((out == NULL) || (cap == 0u)) {
        return 0u;
    }
    out[0] = '\0';
    if (!field_is_safe(code) || !field_is_safe(id) || !field_is_safe(result)) {
        return 0u;
    }
    /* NFR-8 / T-21: never emit a field that looks like a PIN. */
    if (proto_is_pin_like(code) || proto_is_pin_like(id) || proto_is_pin_like(result)) {
        return 0u;
    }
    sbuf_t sb = { out, cap, 0u, true };
    sb_puts(&sb, "$EVT,");
    sb_put_u32(&sb, t_ms);
    sb_putc(&sb, ',');
    sb_puts(&sb, code);
    sb_putc(&sb, ',');
    sb_puts(&sb, id);
    sb_putc(&sb, ',');
    sb_puts(&sb, result);
    const size_t n = finish_frame(&sb);
    if (n == 0u) {
        out[0] = '\0';
    }
    return n;
}

static int8_t hex_val(char c)
{
    if ((c >= '0') && (c <= '9')) {
        return (int8_t)(c - '0');
    }
    if ((c >= 'A') && (c <= 'F')) {
        return (int8_t)(c - 'A' + 10);
    }
    if ((c >= 'a') && (c <= 'f')) {
        return (int8_t)(c - 'a' + 10);
    }
    return -1;
}

proto_status_t proto_parse(const char *line, size_t len, proto_frame_t *f)
{
    f->n_fields = 0u;
    f->crc_rx = 0u;
    f->crc_calc = 0u;
    f->buf[0] = '\0';

    /* strip trailing CR, LF, spaces */
    while ((len > 0u) && ((line[len - 1u] == '\r') || (line[len - 1u] == '\n') ||
                          (line[len - 1u] == ' '))) {
        len--;
    }
    if ((len == 0u) || (line[0] != '$')) {
        return PROTO_ERR_NO_START;
    }
    /* minimum "$X*CC" -> '*' must be exactly at len-3 */
    if ((len < 4u) || (line[len - 3u] != '*')) {
        return PROTO_ERR_NO_STAR;
    }
    const size_t body_len = len - 4u;     /* between '$' and '*' */
    const char *body = &line[1];
    for (size_t i = 0u; i < body_len; i++) {
        const char c = body[i];
        if ((c == '$') || (c == '*') || (c < 0x20) || (c > 0x7E)) {
            return PROTO_ERR_BAD_CHAR;
        }
    }
    const int8_t hi = hex_val(line[len - 2u]);
    const int8_t lo = hex_val(line[len - 1u]);
    if ((hi < 0) || (lo < 0)) {
        return PROTO_ERR_BAD_HEX;
    }
    if (body_len >= sizeof f->buf) {
        return PROTO_ERR_TOO_LONG;
    }

    f->crc_rx = (uint8_t)(((uint8_t)hi << 4) | (uint8_t)lo);
    f->crc_calc = proto_crc8((const uint8_t *)body, body_len, 0u);

    /* copy and split on ',' */
    uint8_t n = 0u;
    f->field[n] = &f->buf[0];
    n++;
    for (size_t i = 0u; i < body_len; i++) {
        if (body[i] == ',') {
            f->buf[i] = '\0';
            if (n >= PROTO_MAX_FIELDS) {
                f->n_fields = n;
                return PROTO_ERR_TOO_MANY_FIELDS;
            }
            f->field[n] = &f->buf[i + 1u];
            n++;
        } else {
            f->buf[i] = body[i];
        }
    }
    f->buf[body_len] = '\0';
    f->n_fields = n;

    return (f->crc_rx == f->crc_calc) ? PROTO_OK : PROTO_ERR_CRC;
}

size_t proto_format_user(char *out, size_t cap, uint8_t idx)
{
    if ((out == NULL) || (cap < 4u) || (idx > 99u)) {
        return 0u;
    }
    out[0] = 'U';
    out[1] = (char)('0' + (char)(idx / 10u));
    out[2] = (char)('0' + (char)(idx % 10u));
    out[3] = '\0';
    return 3u;
}

size_t proto_format_uid2(char *out, size_t cap, const uint8_t *uid, uint8_t uid_len)
{
    if ((out == NULL) || (uid == NULL) || (uid_len < 2u) || (cap < 9u)) {
        return 0u;
    }
    sbuf_t sb = { out, cap, 0u, true };
    sb_puts(&sb, EVT_ID_UID_PREFIX);
    for (uint8_t i = 0u; i < 2u; i++) {
        sb_putc(&sb, HEX_UC[(uid[i] >> 4) & 0x0Fu]);
        sb_putc(&sb, HEX_UC[uid[i] & 0x0Fu]);
    }
    if (!sb.ok) {
        out[0] = '\0';
        return 0u;
    }
    out[sb.len] = '\0';
    return sb.len;
}

size_t proto_format_u32(char *out, size_t cap, uint32_t v)
{
    if (out == NULL) {
        return 0u;
    }
    sbuf_t sb = { out, cap, 0u, true };
    sb_put_u32(&sb, v);
    if (!sb.ok) {
        if (cap > 0u) {
            out[0] = '\0';
        }
        return 0u;
    }
    out[sb.len] = '\0';
    return sb.len;
}

size_t proto_format_volts(char *out, size_t cap, uint32_t mv)
{
    if (out == NULL) {
        return 0u;
    }
    const uint32_t cv = (mv + 5u) / 10u;          /* centivolts, rounded */
    const uint32_t frac = cv % 100u;
    sbuf_t sb = { out, cap, 0u, true };
    sb_put_u32(&sb, cv / 100u);
    sb_putc(&sb, '.');
    sb_putc(&sb, (char)('0' + (char)(frac / 10u)));
    sb_putc(&sb, (char)('0' + (char)(frac % 10u)));
    sb_putc(&sb, 'V');
    if (!sb.ok) {
        if (cap > 0u) {
            out[0] = '\0';
        }
        return 0u;
    }
    out[sb.len] = '\0';
    return sb.len;
}

const char *proto_reset_cause_str(port_reset_cause_t cause)
{
    switch (cause) {
    case PORT_RESET_POR:  return RES_RST_POR;
    case PORT_RESET_PIN:  return RES_RST_PIN;
    case PORT_RESET_SFT:  return RES_RST_SFT;
    case PORT_RESET_IWDG: return RES_RST_IWDG;
    case PORT_RESET_WWDG: return RES_RST_WWDG;
    case PORT_RESET_LPWR: return RES_RST_LPWR;
    case PORT_RESET_UNKNOWN:
    default:              return RES_RST_UNKNOWN;
    }
}
