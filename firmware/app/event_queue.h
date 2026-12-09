/*
 * DualKey - event_queue.h
 * Origin: own.
 * Purpose: 32-entry ring buffer between ISRs (producers) and the main loop
 *          (single consumer), proposal 7.1.
 * Requirements: FR-2, FR-11, NFR-1, NFR-2 (events must never be lost silently).
 *
 * Concurrency: several ISRs at different NVIC priorities push into the same
 * queue (EXTI0 prio 1, TIM3 prio 2, EXTI1 prio 3, USART1 prio 4), so a push can
 * be pre-empted by another push. Push and pop therefore run inside a short
 * critical section (port_irq_save/restore, which restores PRIMASK instead of
 * blindly re-enabling). Worst-case IRQ-off time is a few dozen cycles.
 * If the queue is full the new event is dropped and counted (eq_dropped()).
 */
#ifndef DUALKEY_EVENT_QUEUE_H
#define DUALKEY_EVENT_QUEUE_H

#include <stdbool.h>
#include <stdint.h>

#include "config.h"

typedef enum {
    EV_NONE = 0,
    EV_KEY,          /* arg = key char ('0'..'9', 'A'..'D', '*', '#')  */
    EV_CARD,         /* card detected (UID kept by the RFID module)     */
    EV_EXIT,         /* exit button (EXTI0)                             */
    EV_DOOR,         /* arg = 1 open, 0 closed (EXTI1)                  */
    EV_TIMER,        /* arg = software timer id                         */
    EV_UART_LINE,    /* a complete command line is in the RX buffer     */
    EV_SUPPLY,       /* arg = 1 low, 0 ok                               */
    EV__COUNT
} event_type_t;

typedef struct {
    uint8_t  type;   /* event_type_t */
    uint8_t  arg;
    uint16_t reserved;
    uint32_t t_ms;   /* time stamp at capture */
} event_t;

typedef struct {
    event_t           buf[CFG_EVENT_QUEUE_LEN];
    volatile uint32_t head;      /* total pushed (free-running) */
    volatile uint32_t tail;      /* total popped (free-running) */
    volatile uint32_t dropped;   /* pushes refused because full */
    volatile uint32_t high_water;/* max fill level seen        */
} event_queue_t;

void     eq_init(event_queue_t *q);
bool     eq_push(event_queue_t *q, const event_t *ev);   /* ISR or main */
bool     eq_pop(event_queue_t *q, event_t *ev);          /* main loop only */
uint32_t eq_count(const event_queue_t *q);
uint32_t eq_dropped(const event_queue_t *q);
uint32_t eq_high_water(const event_queue_t *q);

#endif /* DUALKEY_EVENT_QUEUE_H */
