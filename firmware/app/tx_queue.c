/*
 * DualKey - tx_queue.c
 * Origin: own.
 * Purpose: SPSC frame queue, see tx_queue.h.
 * Requirements: FR-10, T-11, T-23.
 */
#include "tx_queue.h"

#include <string.h>

#define TXQ_MASK (CFG_TX_QUEUE_FRAMES - 1u)

void txq_init(tx_queue_t *q)
{
    memset(q, 0, sizeof *q);
}

uint32_t txq_count(const tx_queue_t *q)
{
    return q->head - q->tail;
}

uint32_t txq_free(const tx_queue_t *q)
{
    return CFG_TX_QUEUE_FRAMES - txq_count(q);
}

bool txq_push(tx_queue_t *q, const char *data, size_t len)
{
    if ((data == NULL) || (len == 0u) || (len >= PROTO_MAX_LINE)) {
        return false;
    }
    if (txq_free(q) == 0u) {
        q->dropped++;
        return false;
    }
    const uint32_t i = q->head & TXQ_MASK;
    memcpy(q->slot[i], data, len);
    q->len[i] = (uint8_t)len;
    q->head = q->head + 1u;          /* publish after the slot is complete */
    return true;
}

const char *txq_peek(const tx_queue_t *q, size_t *len)
{
    if (txq_count(q) == 0u) {
        *len = 0u;
        return NULL;
    }
    const uint32_t i = q->tail & TXQ_MASK;
    *len = q->len[i];
    return q->slot[i];
}

void txq_pop(tx_queue_t *q)
{
    if (txq_count(q) != 0u) {
        q->tail = q->tail + 1u;
    }
}
