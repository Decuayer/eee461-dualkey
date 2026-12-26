/*
 * DualKey - auth.c
 * Origin: own.
 * Purpose: PIN hash / compare / wipe, see auth.h.
 * Requirements: FR-3, NFR-8.
 */
#include "auth.h"

#include "config.h"

uint32_t fnv1a32(const uint8_t *data, size_t len, uint32_t h)
{
    for (size_t i = 0u; i < len; i++) {
        h ^= data[i];
        h *= AUTH_FNV_PRIME;
    }
    return h;
}

bool auth_pin_format_ok(const char *pin, size_t len)
{
    if ((pin == NULL) || (len != CFG_PIN_DIGITS)) {
        return false;
    }
    for (size_t i = 0u; i < len; i++) {
        if ((pin[i] < '0') || (pin[i] > '9')) {
            return false;
        }
    }
    return true;
}

uint32_t auth_pin_hash(const char *pin, size_t len, uint16_t salt)
{
    const uint8_t s[2] = { (uint8_t)(salt & 0xFFu), (uint8_t)(salt >> 8) };
    uint32_t h = fnv1a32(s, 2u, AUTH_FNV_OFFSET);
    return fnv1a32((const uint8_t *)pin, len, h);
}

bool auth_hash_equal(uint32_t a, uint32_t b)
{
    uint32_t diff = 0u;
    for (unsigned i = 0u; i < 4u; i++) {
        diff |= ((a >> (8u * i)) ^ (b >> (8u * i))) & 0xFFu;
    }
    return diff == 0u;
}

void auth_wipe(void *p, size_t n)
{
    volatile uint8_t *v = (volatile uint8_t *)p;
    for (size_t i = 0u; i < n; i++) {
        v[i] = 0u;
    }
}

uint16_t auth_make_salt(uint32_t entropy)
{
    const uint8_t e[4] = { (uint8_t)entropy, (uint8_t)(entropy >> 8),
                           (uint8_t)(entropy >> 16), (uint8_t)(entropy >> 24) };
    const uint32_t h = fnv1a32(e, 4u, AUTH_FNV_OFFSET);
    const uint16_t s = (uint16_t)((h >> 16) ^ (h & 0xFFFFu));
    return (s == 0u) ? 1u : s;
}
