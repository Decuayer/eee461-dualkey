/*
 * DualKey - user_store.c
 * Origin: own.
 * Purpose: A/B flash user table, see user_store.h.
 * Requirements: FR-8, FR-9, T-9.
 */
#include "user_store.h"

#include <string.h>

#include "port_crc32.h"
#include "port_flash.h"

static uint32_t image_crc(const uint32_t img[US_WORDS])
{
    uint32_t tmp[US_WORDS];
    memcpy(tmp, img, sizeof tmp);
    tmp[3] = 0u;
    return port_crc32_words(tmp, US_WORDS);
}

void us_encode(const user_store_t *us, uint32_t img[US_WORDS])
{
    memset(img, 0, US_WORDS * sizeof(uint32_t));
    img[0] = US_MAGIC;
    img[1] = US_VERSION | ((uint32_t)us_count(us) << 16);
    img[2] = us->seq;
    for (uint32_t i = 0u; i < CFG_MAX_USERS; i++) {
        const user_rec_t *r = &us->rec[i];
        uint32_t *w = &img[4u + 4u * i];
        if ((r->flags & US_FLAG_USED) == 0u) {
            continue;                                   /* free slot: all zero */
        }
        w[0] = (uint32_t)r->uid_len | ((uint32_t)r->uid[0] << 8) |
               ((uint32_t)r->uid[1] << 16) | ((uint32_t)r->uid[2] << 24);
        w[1] = (uint32_t)r->uid[3] | ((uint32_t)r->uid[4] << 8) |
               ((uint32_t)r->uid[5] << 16) | ((uint32_t)r->uid[6] << 24);
        w[2] = r->pin_hash;
        w[3] = (uint32_t)r->salt | ((uint32_t)r->flags << 16);
    }
    img[3] = image_crc(img);
}

bool us_decode(const uint32_t img[US_WORDS], user_store_t *us)
{
    if ((img[0] != US_MAGIC) || ((img[1] & 0xFFFFu) != US_VERSION) ||
        (img[3] != image_crc(img))) {
        return false;
    }
    user_store_t t;
    memset(&t, 0, sizeof t);
    uint32_t used = 0u;
    for (uint32_t i = 0u; i < CFG_MAX_USERS; i++) {
        const uint32_t *w = &img[4u + 4u * i];
        user_rec_t *r = &t.rec[i];
        r->flags = (uint8_t)((w[3] >> 16) & 0xFFu);
        if ((r->flags & US_FLAG_USED) == 0u) {
            if ((w[0] | w[1] | w[2] | w[3]) != 0u) {
                return false;                           /* free slots are zero */
            }
            continue;
        }
        r->uid_len = (uint8_t)(w[0] & 0xFFu);
        if ((r->uid_len != 4u) && (r->uid_len != 7u)) {
            return false;
        }
        r->uid[0] = (uint8_t)(w[0] >> 8);
        r->uid[1] = (uint8_t)(w[0] >> 16);
        r->uid[2] = (uint8_t)(w[0] >> 24);
        r->uid[3] = (uint8_t)w[1];
        r->uid[4] = (uint8_t)(w[1] >> 8);
        r->uid[5] = (uint8_t)(w[1] >> 16);
        r->uid[6] = (uint8_t)(w[1] >> 24);
        r->pin_hash = w[2];
        r->salt = (uint16_t)(w[3] & 0xFFFFu);
        used++;
    }
    if (used != (img[1] >> 16)) {
        return false;
    }
    t.seq = img[2];
    *us = t;
    return true;
}

static bool page_erased(const uint32_t img[US_WORDS])
{
    for (uint32_t i = 0u; i < US_WORDS; i++) {
        if (img[i] != 0xFFFFFFFFu) {
            return false;
        }
    }
    return true;
}

us_load_t us_load(user_store_t *us)
{
    static uint32_t img[2][US_WORDS];                   /* 672 B, not on the stack */
    user_store_t s[2];
    bool ok[2];
    bool erased = true;
    for (uint8_t p = 0u; p < 2u; p++) {
        port_flash_read(p, img[p], US_WORDS);
        ok[p] = us_decode(img[p], &s[p]);
        erased = erased && page_erased(img[p]);
    }
    uint8_t pick = US_PAGE_NONE;
    if (ok[0] && ok[1]) {
        pick = ((int32_t)(s[1].seq - s[0].seq) > 0) ? 1u : 0u;
    } else if (ok[0]) {
        pick = 0u;
    } else if (ok[1]) {
        pick = 1u;
    } else {
        /* nothing valid */
    }
    if (pick == US_PAGE_NONE) {
        memset(us, 0, sizeof *us);
        us->active = US_PAGE_NONE;
        return erased ? US_LOAD_EMPTY : US_LOAD_CRC_FAIL;
    }
    *us = s[pick];
    us->active = pick;
    return (pick == 0u) ? US_LOAD_PAGE_A : US_LOAD_PAGE_B;
}

static bool save(user_store_t *us)
{
    static uint32_t img[US_WORDS];
    const uint8_t target = (us->active == 0u) ? 1u : 0u;   /* NONE -> A */
    us->seq++;
    us_encode(us, img);
    bool ok = port_flash_erase(target) && port_flash_program(target, img, US_WORDS);
    if (ok) {
        static uint32_t back[US_WORDS];
        port_flash_read(target, back, US_WORDS);
        ok = (memcmp(img, back, sizeof img) == 0);
    }
    if (!ok) {
        us->seq--;
        return false;
    }
    us->active = target;
    return true;
}

uint8_t us_count(const user_store_t *us)
{
    uint8_t n = 0u;
    for (uint32_t i = 0u; i < CFG_MAX_USERS; i++) {
        if ((us->rec[i].flags & US_FLAG_USED) != 0u) {
            n++;
        }
    }
    return n;
}

bool us_used(const user_store_t *us, uint8_t idx)
{
    return (idx < CFG_MAX_USERS) && ((us->rec[idx].flags & US_FLAG_USED) != 0u);
}

bool us_is_master(const user_store_t *us, uint8_t idx)
{
    return us_used(us, idx) && ((us->rec[idx].flags & US_FLAG_MASTER) != 0u);
}

const user_rec_t *us_get(const user_store_t *us, uint8_t idx)
{
    return us_used(us, idx) ? &us->rec[idx] : NULL;
}

int us_find(const user_store_t *us, const uint8_t *uid, uint8_t uid_len)
{
    for (uint8_t i = 0u; i < CFG_MAX_USERS; i++) {
        const user_rec_t *r = &us->rec[i];
        if (((r->flags & US_FLAG_USED) != 0u) && (r->uid_len == uid_len) &&
            (memcmp(r->uid, uid, uid_len) == 0)) {
            return (int)i;
        }
    }
    return -1;
}

us_err_t us_add(user_store_t *us, const uint8_t *uid, uint8_t uid_len,
                uint32_t pin_hash, uint16_t salt, bool master, uint8_t *idx)
{
    if ((uid == NULL) || ((uid_len != 4u) && (uid_len != 7u))) {
        return US_ERR_RANGE;
    }
    if (us_find(us, uid, uid_len) >= 0) {
        return US_ERR_DUP;
    }
    uint8_t slot = 0u;
    while ((slot < CFG_MAX_USERS) && us_used(us, slot)) {
        slot++;
    }
    if (slot == CFG_MAX_USERS) {
        return US_ERR_FULL;
    }
    user_rec_t *r = &us->rec[slot];
    memset(r, 0, sizeof *r);
    r->uid_len = uid_len;
    memcpy(r->uid, uid, uid_len);
    r->pin_hash = pin_hash;
    r->salt = salt;
    r->flags = (uint8_t)(US_FLAG_USED | (master ? US_FLAG_MASTER : 0u));
    if (!save(us)) {
        memset(r, 0, sizeof *r);                       /* revert RAM copy */
        return US_ERR_FLASH;
    }
    *idx = slot;
    return US_OK;
}

us_err_t us_delete(user_store_t *us, uint8_t idx)
{
    if (!us_used(us, idx)) {
        return US_ERR_RANGE;
    }
    const user_rec_t old = us->rec[idx];
    memset(&us->rec[idx], 0, sizeof us->rec[idx]);
    if (!save(us)) {
        us->rec[idx] = old;
        return US_ERR_FLASH;
    }
    return US_OK;
}
