/*
 * DualKey - usart1_io.c
 * Origin: own (register-level, CMSIS stm32f103xb.h; no HAL_DMA_* / HAL_UART_* calls).
 * Purpose: USART1 TX by DMA1 Channel 4 from the 16-frame queue, RX by RXNE IRQ.
 * Requirements: FR-9, FR-10 (16-frame TX queue, overflow counted), T-11, T-23.
 *
 * DMA (RM0008 13.3.7 table 78: USART1_TX = DMA1 Channel 4):
 *   CPAR = &USART1->DR, CMAR = frame, CNDTR = length,
 *   CCR = MINC | DIR (memory -> peripheral) | PL medium | 8-bit sizes | TCIE | TEIE | EN.
 *   USART1_CR3.DMAT = 1 (RM0008 27.3.13): every TXE requests one DMA byte.
 *   TC interrupt (prio 5): clear with IFCR.CGIF4, disable the channel (CNDTR can only be
 *   written while EN = 0, 13.4.3), pop the frame, start the next one.
 *   A 48-byte frame takes 4.2 ms on the wire and ~0 CPU time.
 * SIM_BUILD (Wokwi has no DMA): same queue, bytes written by the TXE interrupt.
 * RX (27.6.1): RXNE IRQ reads SR then DR, which also clears ORE/NE/FE; bytes go to
 *   app/line_rx; a complete line posts EV_UART_LINE.
 * Producer/consumer: port_uart_write() runs in the main loop only. The "is a transfer
 *   running" check and the start of a transfer happen with IRQs masked so the TC ISR
 *   and the main loop can never both start one.
 */
#include "usart1_io.h"

#include "config.h"
#include "line_rx.h"
#include "port_irq.h"
#include "port_uart.h"
#include "stm32f1xx.h"
#include "testpin.h"
#include "ts_tim4.h"
#include "tx_queue.h"

#define NVIC_PRIO_USART1     4u
#define NVIC_PRIO_DMA1_CH4   5u

static tx_queue_t s_txq;          /* 2 KB */
static line_rx_t s_lrx;
static event_queue_t *s_q;
static volatile bool s_busy;
static volatile uint32_t s_tx_errors;

#ifdef SIM_BUILD
static const char *volatile s_tx_ptr;
static volatile uint32_t s_tx_left;
#endif

/* IRQs masked or in a TX-complete ISR. */
static void start_next(void)
{
    size_t n = 0u;
    const char *p = txq_peek(&s_txq, &n);
    if (p == NULL) {
        s_busy = false;
        TP_T23_CLR();
        return;
    }
    s_busy = true;
    TP_T23_SET();
#ifdef SIM_BUILD
    s_tx_ptr = p;
    s_tx_left = (uint32_t)n;
    USART1->CR1 |= USART_CR1_TXEIE;
#else
    DMA1_Channel4->CCR &= ~DMA_CCR_EN;
    DMA1_Channel4->CMAR = (uint32_t)(uintptr_t)p;
    DMA1_Channel4->CNDTR = (uint32_t)n;
    DMA1_Channel4->CCR |= DMA_CCR_EN;
#endif
}

void usart1_io_init(event_queue_t *q)
{
    s_q = q;
    txq_init(&s_txq);
    lrx_init(&s_lrx);
    s_busy = false;

#ifndef SIM_BUILD
    RCC->AHBENR |= RCC_AHBENR_DMA1EN;
    (void)RCC->AHBENR;
    DMA1_Channel4->CCR = 0u;
    DMA1->IFCR = DMA_IFCR_CGIF4;
    DMA1_Channel4->CPAR = (uint32_t)(uintptr_t)&USART1->DR;
    DMA1_Channel4->CCR = DMA_CCR_MINC | DMA_CCR_DIR | DMA_CCR_PL_0 | DMA_CCR_TCIE | DMA_CCR_TEIE;
    USART1->CR3 |= USART_CR3_DMAT;
    NVIC_SetPriority(DMA1_Channel4_IRQn, NVIC_PRIO_DMA1_CH4);
    NVIC_ClearPendingIRQ(DMA1_Channel4_IRQn);
    NVIC_EnableIRQ(DMA1_Channel4_IRQn);
#endif
    (void)USART1->SR;
    (void)USART1->DR;                               /* drop a stale byte / ORE */
    USART1->CR1 |= USART_CR1_RXNEIE;
    NVIC_SetPriority(USART1_IRQn, NVIC_PRIO_USART1);
    NVIC_ClearPendingIRQ(USART1_IRQn);
    NVIC_EnableIRQ(USART1_IRQn);
}

bool port_uart_write(const char *data, size_t len)
{
    const bool ok = txq_push(&s_txq, data, len);
    const uint32_t pm = port_irq_save();
    if (!s_busy) {
        start_next();
    }
    port_irq_restore(pm);
    return ok;
}

uint32_t port_uart_tx_dropped(void)
{
    return s_txq.dropped;
}

uint32_t port_uart_tx_free(void)
{
    return txq_free(&s_txq);
}

uint32_t usart1_io_tx_errors(void)
{
    return s_tx_errors;
}

bool port_uart_take_line(char *out, size_t cap, size_t *len, bool *too_long)
{
    return lrx_take(&s_lrx, out, cap, len, too_long);
}

#ifndef SIM_BUILD
void DMA1_Channel4_IRQHandler(void)
{
    const uint32_t isr = DMA1->ISR;
    DMA1->IFCR = DMA_IFCR_CGIF4;                   /* clears TC, HT, TE of channel 4 */
    if ((isr & DMA_ISR_TEIF4) != 0u) {
        s_tx_errors = s_tx_errors + 1u;            /* channel was disabled by hardware */
    }
    DMA1_Channel4->CCR &= ~DMA_CCR_EN;
    txq_pop(&s_txq);
    start_next();
}
#endif

void USART1_IRQHandler(void)
{
    const uint32_t sr = USART1->SR;
    if ((sr & (USART_SR_RXNE | USART_SR_ORE)) != 0u) {
        const uint8_t b = (uint8_t)(USART1->DR & 0xFFu);   /* SR then DR: clears ORE */
        if (lrx_feed(&s_lrx, b)) {
            const event_t ev = { EV_UART_LINE, 0u, 0u, ts_now_ms() };
            (void)eq_push(s_q, &ev);
        }
    }
#ifdef SIM_BUILD
    if (((USART1->CR1 & USART_CR1_TXEIE) != 0u) && ((sr & USART_SR_TXE) != 0u)) {
        if (s_tx_left > 0u) {
            USART1->DR = (uint8_t)*s_tx_ptr;
            s_tx_ptr++;
            s_tx_left--;
        }
        if (s_tx_left == 0u) {
            USART1->CR1 &= ~USART_CR1_TXEIE;
            txq_pop(&s_txq);
            start_next();
        }
    }
#endif
}
