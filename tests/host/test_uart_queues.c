/*
 * DualKey - test_uart_queues.c
 * Origin: own.
 * Purpose: host tests for the TX frame queue (DMA side) and the RX line assembler.
 * Requirements: FR-9, FR-10, T-11, T-23.
 */
#include <stdio.h>
#include <string.h>

#include "check.h"
#include "line_rx.h"
#include "tx_queue.h"

static tx_queue_t s_q;      /* 2 KB: static, like on the target */
static line_rx_t s_l;

static void test_txq_fifo_and_full(void)
{
    txq_init(&s_q);
    size_t n = 99u;
    CHECK(txq_peek(&s_q, &n) == NULL && n == 0u);
    char f[32];
    for (unsigned i = 0u; i < CFG_TX_QUEUE_FRAMES; i++) {
        const int k = snprintf(f, sizeof f, "F%02u\r\n", i);
        CHECK(txq_push(&s_q, f, (size_t)k));
    }
    CHECK(txq_free(&s_q) == 0u);
    CHECK(!txq_push(&s_q, "X\r\n", 3u));          /* 17th: dropped and counted */
    CHECK(!txq_push(&s_q, "Y\r\n", 3u));
    CHECK(s_q.dropped == 2u);
    for (unsigned i = 0u; i < CFG_TX_QUEUE_FRAMES; i++) {
        const char *p = txq_peek(&s_q, &n);
        snprintf(f, sizeof f, "F%02u\r\n", i);
        CHECK(p != NULL && n == strlen(f) && memcmp(p, f, n) == 0);
        txq_pop(&s_q);
    }
    CHECK(txq_count(&s_q) == 0u);
    txq_pop(&s_q);                                /* pop on empty is harmless */
    CHECK(txq_count(&s_q) == 0u);
}

static void test_txq_bad_len(void)
{
    txq_init(&s_q);
    char big[PROTO_MAX_LINE];
    memset(big, 'a', sizeof big);
    CHECK(!txq_push(&s_q, big, PROTO_MAX_LINE));  /* needs room for NUL-free max-1 */
    CHECK(txq_push(&s_q, big, PROTO_MAX_LINE - 1u));
    CHECK(!txq_push(&s_q, big, 0u));
    CHECK(!txq_push(&s_q, NULL, 3u));
    CHECK(s_q.dropped == 0u);                     /* caller bugs are not "overflow" */
}

static void test_txq_counter_wrap(void)
{
    txq_init(&s_q);
    s_q.head = 0xFFFFFFFEu;                       /* free-running counters wrap */
    s_q.tail = 0xFFFFFFFEu;
    for (unsigned i = 0u; i < 5u; i++) {
        CHECK(txq_push(&s_q, "ab", 2u));
    }
    CHECK(txq_count(&s_q) == 5u);
    size_t n;
    for (unsigned i = 0u; i < 5u; i++) {
        CHECK(txq_peek(&s_q, &n) != NULL);
        txq_pop(&s_q);
    }
    CHECK(txq_count(&s_q) == 0u && s_q.tail == 3u);
}

static void feed(const char *s)
{
    for (size_t i = 0u; s[i] != '\0'; i++) {
        (void)lrx_feed(&s_l, (uint8_t)s[i]);
    }
}

static void test_lrx_basic(void)
{
    lrx_init(&s_l);
    char out[PROTO_MAX_LINE];
    size_t n;
    bool tl;
    CHECK(!lrx_take(&s_l, out, sizeof out, &n, &tl));
    feed("noise\r\n$CMD,LIST*00\r\n");
    CHECK(lrx_take(&s_l, out, sizeof out, &n, &tl));
    CHECK(strcmp(out, "$CMD,LIST*00") == 0 && n == 12u && !tl);
    CHECK(!lrx_take(&s_l, out, sizeof out, &n, &tl));
    feed("\n\r\n");                               /* empty lines: nothing */
    CHECK(!lrx_take(&s_l, out, sizeof out, &n, &tl));
}

static void test_lrx_restart_and_drop(void)
{
    lrx_init(&s_l);
    char out[PROTO_MAX_LINE];
    size_t n;
    bool tl;
    feed("$CMD,AD$CMD,DEL,3*00\n");               /* a new '$' restarts the line */
    CHECK(lrx_take(&s_l, out, sizeof out, &n, &tl));
    CHECK(strcmp(out, "$CMD,DEL,3*00") == 0);
    feed("$A\n$B\n");                             /* second line while first waits */
    CHECK(s_l.dropped == 1u);
    CHECK(lrx_take(&s_l, out, sizeof out, &n, &tl) && strcmp(out, "$A") == 0);
}

static void test_lrx_too_long(void)
{
    lrx_init(&s_l);
    char out[PROTO_MAX_LINE];
    size_t n;
    bool tl;
    (void)lrx_feed(&s_l, '$');
    for (int i = 0; i < 300; i++) {
        (void)lrx_feed(&s_l, 'x');
    }
    CHECK(lrx_feed(&s_l, '\n'));
    CHECK(lrx_take(&s_l, out, sizeof out, &n, &tl));
    CHECK(tl && n == PROTO_MAX_LINE - 1u);
    feed("$OK\r");                                /* next line is clean again */
    CHECK(lrx_take(&s_l, out, sizeof out, &n, &tl) && !tl && strcmp(out, "$OK") == 0);
    feed("$12345\n");
    CHECK(lrx_take(&s_l, out, 4u, &n, &tl) && n == 3u && strcmp(out, "$12") == 0);
}

/* NFR-8: after a line was taken no byte of it stays in the assembler. */
static bool holds(const char *needle)
{
    const char *p = (const char *)&s_l;
    const size_t n = strlen(needle);
    for (size_t i = 0u; i + n <= sizeof s_l; i++) {
        if (memcmp(&p[i], needle, n) == 0) {
            return true;
        }
    }
    return false;
}

static void test_lrx_wipes_pin(void)
{
    char out[PROTO_MAX_LINE];
    size_t n = 0u;
    bool tl = false;
    lrx_init(&s_l);
    feed("$CMD,ADD,11223344,2580*00\n");
    CHECK(holds("2580"));
    CHECK(lrx_take(&s_l, out, sizeof out, &n, &tl));
    CHECK(!holds("2580") && !holds("258"));
    feed("$CMD,ADD,11223344,2580$");             /* aborted by a new '$' */
    CHECK(!holds("2580"));
    feed("A\n$CMD,ADD,11223344,2580*00\n");      /* dropped: slot still full */
    CHECK(!holds("2580"));
}

int main(void)
{
    RUN(test_txq_fifo_and_full);
    RUN(test_txq_bad_len);
    RUN(test_txq_counter_wrap);
    RUN(test_lrx_basic);
    RUN(test_lrx_restart_and_drop);
    RUN(test_lrx_too_long);
    RUN(test_lrx_wipes_pin);
    return CHECK_DONE();
}
