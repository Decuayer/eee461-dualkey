/*
 * DualKey - event_queue.c
 * Origin: own.
 * Purpose: fixed-size event ring buffer, see event_queue.h for the concurrency rules.
 * Requirements: FR-2, FR-11, NFR-1, NFR-2.
 */
#include "event_queue.h"

#include "port_irq.h"

#define EQ_MASK (CFG_EVENT_QUEUE_LEN - 1u)

void eq_init(event_queue_t *q)
{
    const uint32_t pm = port_irq_save();
    q->head = 0u;
    q->tail = 0u;
    q->dropped = 0u;
    q->high_water = 0u;
    port_irq_restore(pm);
}

bool eq_push(event_queue_t *q, const event_t *ev)
{
    bool ok = false;
    const uint32_t pm = port_irq_save();
    const uint32_t used = q->head - q->tail;   /* unsigned wrap is well defined */
    if (used < CFG_EVENT_QUEUE_LEN) {
        q->buf[q->head & EQ_MASK] = *ev;
        q->head = q->head + 1u;
        if ((used + 1u) > q->high_water) {
            q->high_water = used + 1u;
        }
        ok = true;
    } else {
        q->dropped = q->dropped + 1u;
    }
    port_irq_restore(pm);
    return ok;
}

bool eq_pop(event_queue_t *q, event_t *ev)
{
    bool ok = false;
    const uint32_t pm = port_irq_save();
    if (q->head != q->tail) {
        *ev = q->buf[q->tail & EQ_MASK];
        q->buf[q->tail & EQ_MASK].arg = 0u;    /* NFR-8: arg may be a PIN key */
        q->tail = q->tail + 1u;
        ok = true;
    }
    port_irq_restore(pm);
    return ok;
}

uint32_t eq_count(const event_queue_t *q)
{
    const uint32_t pm = port_irq_save();
    const uint32_t n = q->head - q->tail;
    port_irq_restore(pm);
    return n;
}

uint32_t eq_dropped(const event_queue_t *q)
{
    return q->dropped;   /* single aligned 32-bit read is atomic on Cortex-M3 */
}

uint32_t eq_high_water(const event_queue_t *q)
{
    return q->high_water;
}
