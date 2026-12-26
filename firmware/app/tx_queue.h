/*
 * DualKey - tx_queue.h
 * Origin: own.
 * Purpose: 16-frame UART TX queue between the main loop (single producer) and the
 *          TX-complete interrupt (single consumer: DMA1 Ch4 TC on hardware, USART1 TXE
 *          in SIM_BUILD). Pure C, host-tested.
 * Requirements: FR-10 (100 % of events or a counted loss), proposal 7.5 "16-frame TX
 *               queue, overflow counter logged", T-11, T-23.
 *
 * Lock-free SPSC: only the producer writes head, only the consumer writes tail; both
 * are free-running 32-bit counters (index = counter % N). A slot is written completely
 * before head is advanced, and read completely before tail is advanced. On Cortex-M3
 * (single core, in-order stores to normal memory) this needs no barrier beyond
 * volatile; the DMA reads the slot only between start and TC.
 */
#ifndef DUALKEY_TX_QUEUE_H
#define DUALKEY_TX_QUEUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "config.h"
#include "protocol.h"

typedef struct {
    char              slot[CFG_TX_QUEUE_FRAMES][PROTO_MAX_LINE];
    uint8_t           len[CFG_TX_QUEUE_FRAMES];
    volatile uint32_t head;      /* frames pushed (producer) */
    volatile uint32_t tail;      /* frames sent   (consumer) */
    uint32_t          dropped;   /* frames refused: queue full (producer only) */
} tx_queue_t;

void     txq_init(tx_queue_t *q);
/* Producer: copy a frame (1..PROTO_MAX_LINE-1 bytes). False + dropped++ if full;
 * false without counting if len is 0 or too long (caller bug). */
bool     txq_push(tx_queue_t *q, const char *data, size_t len);
/* Consumer: oldest frame, or NULL if empty. Stays valid until txq_pop(). */
const char *txq_peek(const tx_queue_t *q, size_t *len);
void     txq_pop(tx_queue_t *q);
uint32_t txq_count(const tx_queue_t *q);
uint32_t txq_free(const tx_queue_t *q);

#endif /* DUALKEY_TX_QUEUE_H */
