/*
 * DualKey - test_event_queue.c
 * Origin: own.
 * Purpose: host tests for app/event_queue.c: FIFO order, capacity 32,
 *          drop + count on overflow, index wrap-around, balanced critical sections.
 * Requirements: FR-2, FR-11, NFR-1, NFR-2 (proposal 7.1).
 */
#include <stdint.h>

#include "check.h"
#include "event_queue.h"
#include "fake_irq.h"

static event_queue_t q;

static event_t ev(uint8_t type, uint8_t arg, uint32_t t)
{
    event_t e = { type, arg, 0u, t };
    return e;
}

static void test_empty(void)
{
    eq_init(&q);
    event_t e;
    CHECK(!eq_pop(&q, &e));
    CHECK(eq_count(&q) == 0u);
    CHECK(eq_dropped(&q) == 0u);
}

static void test_fifo(void)
{
    eq_init(&q);
    for (uint8_t i = 0u; i < 5u; i++) {
        const event_t e = ev(EV_KEY, (uint8_t)('0' + i), i);
        CHECK(eq_push(&q, &e));
    }
    CHECK(eq_count(&q) == 5u);
    for (uint8_t i = 0u; i < 5u; i++) {
        event_t e;
        CHECK(eq_pop(&q, &e));
        CHECK(e.type == EV_KEY && e.arg == (uint8_t)('0' + i) && e.t_ms == i);
    }
    CHECK(eq_count(&q) == 0u);
}

static void test_full_and_drop(void)
{
    eq_init(&q);
    for (uint32_t i = 0u; i < CFG_EVENT_QUEUE_LEN; i++) {
        const event_t e = ev(EV_TIMER, 0u, i);
        CHECK(eq_push(&q, &e));
    }
    CHECK(eq_count(&q) == CFG_EVENT_QUEUE_LEN);
    const event_t extra = ev(EV_EXIT, 0u, 999u);
    CHECK(!eq_push(&q, &extra));                  /* 33rd is refused ... */
    CHECK(!eq_push(&q, &extra));
    CHECK(eq_dropped(&q) == 2u);                  /* ... and counted */
    CHECK(eq_high_water(&q) == CFG_EVENT_QUEUE_LEN);
    event_t e;
    CHECK(eq_pop(&q, &e) && e.t_ms == 0u);        /* oldest survives, new dropped */
    CHECK(eq_push(&q, &extra));                   /* room again after one pop */
}

static void test_wrap_around(void)
{
    eq_init(&q);
    /* push/pop far more than the capacity so the indices wrap many times */
    uint32_t next_out = 0u;
    for (uint32_t i = 0u; i < 10000u; i++) {
        const event_t e = ev(EV_DOOR, (uint8_t)(i & 1u), i);
        CHECK(eq_push(&q, &e));
        if ((i % 3u) != 0u) {
            event_t o;
            while (eq_pop(&q, &o)) {
                CHECK(o.t_ms == next_out);
                next_out++;
            }
        }
    }
    CHECK(eq_dropped(&q) == 0u);
}

static void test_head_counter_overflow(void)
{
    eq_init(&q);
    q.head = 0xFFFFFFF0u;     /* free-running counters close to 2^32 */
    q.tail = 0xFFFFFFF0u;
    for (uint32_t i = 0u; i < 40u; i++) {
        const event_t e = ev(EV_KEY, 0u, i);
        CHECK(eq_push(&q, &e));
        event_t o;
        CHECK(eq_pop(&q, &o) && o.t_ms == i);
    }
    CHECK(eq_count(&q) == 0u);
}

static void test_critical_sections_balanced(void)
{
    fake_irq_reset();
    eq_init(&q);
    const event_t e = ev(EV_KEY, 1u, 1u);
    (void)eq_push(&q, &e);
    event_t o;
    (void)eq_pop(&q, &o);
    (void)eq_count(&q);
    CHECK(fake_irq_depth == 0);
    CHECK(fake_irq_max_depth == 1);
    CHECK(fake_irq_primask == 0u);     /* interrupts were enabled before: still enabled */
    CHECK(fake_irq_saves >= 4u);

    /* called with interrupts already disabled (e.g. from an ISR in a critical
     * section): PRIMASK must stay disabled afterwards, not be forced on */
    fake_irq_primask = 1u;
    (void)eq_push(&q, &e);
    CHECK(fake_irq_primask == 1u);
    fake_irq_primask = 0u;
}

int main(void)
{
    RUN(test_empty);
    RUN(test_fifo);
    RUN(test_full_and_drop);
    RUN(test_wrap_around);
    RUN(test_head_counter_overflow);
    RUN(test_critical_sections_balanced);
    return CHECK_DONE();
}
