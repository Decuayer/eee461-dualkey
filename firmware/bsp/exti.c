/*
 * DualKey - exti.c
 * Origin: own (register-level, CMSIS stm32f103xb.h; no HAL_GPIO_EXTI_* / HAL_EXTI_*).
 * Purpose: exit button and door sensor interrupts.
 * Requirements: FR-11 (exit works in every state), NFR-2 (< 60 ms to unlock pulse),
 *               FR-4, FR-12.
 *
 * RM0008 9.4.3 AFIO_EXTICR1: EXTI0[3:0] / EXTI1[7:4] = 0000 selects port A.
 * RM0008 10.3 EXTI: IMR (unmask), FTSR/RTSR (edges), PR is rc_w1: write 1 to clear.
 * Inputs: PA0/PA1 input with pull-up (CNF = 10, ODR = 1), 100 nF on the board (6.4).
 * Exit (NVIC prio 1): a falling edge is accepted immediately if the button was seen
 * released for 30 ms (3 TIM3 ticks, exti_tick_10ms); this is the proposal's 30 ms
 * lock-out, measured from release instead of from the press (app/lockout.h).
 * Door (NVIC prio 3): MC-38 closes with the magnet present -> PA1 low = door closed,
 * high = open. Every edge reads the level and only a change is posted: contact bounce
 * that passes the 100 nF filter gives alternating events, the last one always matches
 * the final level.
 * Never blocks: read, compare, push, return.
 */
#include "exti.h"

#include "config.h"
#include "gpio.h"
#include "lockout.h"
#include "port_irq.h"
#include "stm32f1xx.h"
#include "ts_tim4.h"

#define EXIT_PIN       0u
#define DOOR_PIN       1u
#define EXTI0_PRIO     1u
#define EXTI1_PRIO     3u
#define EXIT_ARM_TICKS ((uint8_t)(CFG_EXIT_LOCKOUT_MS / CFG_TICK_MS))

static event_queue_t *s_q;
static press_arm_t s_exit_arm;     /* armed by exti_tick_10ms(), taken by EXTI0 */
static volatile uint8_t s_door_level;   /* last posted level: 1 open, 0 closed */

void exti_init(event_queue_t *q)
{
    s_q = q;
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_AFIOEN;
    (void)RCC->APB2ENR;

    gpio_set(GPIOA, EXIT_PIN);                       /* ODR = 1 -> pull-up */
    gpio_set(GPIOA, DOOR_PIN);
    gpio_pin_cfg(GPIOA, EXIT_PIN, GPIO_CFG_IN_PULL);
    gpio_pin_cfg(GPIOA, DOOR_PIN, GPIO_CFG_IN_PULL);

    AFIO->EXTICR[0] &= ~(AFIO_EXTICR1_EXTI0 | AFIO_EXTICR1_EXTI1);   /* port A */

    EXTI->FTSR |= EXTI_FTSR_TR0 | EXTI_FTSR_TR1;
    EXTI->RTSR |= EXTI_RTSR_TR1;
    EXTI->RTSR &= ~EXTI_RTSR_TR0;
    EXTI->PR = EXTI_PR_PR0 | EXTI_PR_PR1;            /* drop stale pending edges */
    s_door_level = (uint8_t)gpio_read(GPIOA, DOOR_PIN);
    EXTI->IMR |= EXTI_IMR_MR0 | EXTI_IMR_MR1;

    NVIC_SetPriority(EXTI0_IRQn, EXTI0_PRIO);
    NVIC_SetPriority(EXTI1_IRQn, EXTI1_PRIO);
    NVIC_ClearPendingIRQ(EXTI0_IRQn);
    NVIC_ClearPendingIRQ(EXTI1_IRQn);
    NVIC_EnableIRQ(EXTI0_IRQn);
    NVIC_EnableIRQ(EXTI1_IRQn);
}

void exti_tick_10ms(void)
{
    const bool high = gpio_read(GPIOA, EXIT_PIN) != 0u;
    const uint32_t pm = port_irq_save();          /* EXTI0 (prio 1) may pre-empt */
    press_arm_tick(&s_exit_arm, high, EXIT_ARM_TICKS);
    port_irq_restore(pm);
}

bool exti_door_is_open(void)
{
    return gpio_read(GPIOA, DOOR_PIN) != 0u;
}

void EXTI0_IRQHandler(void)
{
    EXTI->PR = EXTI_PR_PR0;
    const uint32_t now = ts_now_ms();
    if (press_arm_take(&s_exit_arm)) {
        const event_t ev = { EV_EXIT, 0u, 0u, now };
        (void)eq_push(s_q, &ev);   /* a full queue is counted in eq_dropped() */
    }
}

void EXTI1_IRQHandler(void)
{
    EXTI->PR = EXTI_PR_PR1;
    const uint8_t level = (uint8_t)gpio_read(GPIOA, DOOR_PIN);
    if (level != s_door_level) {
        s_door_level = level;
        const event_t ev = { EV_DOOR, level, 0u, ts_now_ms() };
        (void)eq_push(s_q, &ev);
    }
}
