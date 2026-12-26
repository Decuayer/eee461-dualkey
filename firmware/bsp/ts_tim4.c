/*
 * DualKey - ts_tim4.c
 * Origin: own (register-level, CMSIS stm32f103xb.h; no HAL_TIM_*).
 * Purpose: TIM4 1 MHz free-running counter, overflow counted in the TIM4 ISR
 *          (NVIC priority 7, the lowest), race-free 64-bit read (ts_compose.h).
 * Requirements: NFR-1, NFR-2, FR-10.
 *
 * RM0008 15.4: PSC = 71 -> 72 MHz / 72 = 1 MHz (TIM4 kernel clock is 2 x PCLK1,
 * checked by clock_verify()); ARR = 0xFFFF -> update every 65.536 ms.
 * TIMx_SR is rc_w0: write 0 to clear a flag, 1 leaves it unchanged.
 */
#include "ts_tim4.h"

#include "config.h"
#include "stm32f1xx.h"
#include "ts_compose.h"

#define TIM4_NVIC_PRIO 7u

static volatile uint32_t s_overflows;

void ts_tim4_init(void)
{
    RCC->APB1ENR |= RCC_APB1ENR_TIM4EN;
    (void)RCC->APB1ENR;

    TIM4->CR1 = TIM_CR1_URS;          /* UG below must not raise an update interrupt */
    TIM4->PSC = CFG_TIM4_PSC;
    TIM4->ARR = 0xFFFFu;
    TIM4->CNT = 0u;
    TIM4->EGR = TIM_EGR_UG;           /* load the PSC preload now */
    TIM4->SR = 0u;
    s_overflows = 0u;
    TIM4->DIER = TIM_DIER_UIE;

    NVIC_SetPriority(TIM4_IRQn, TIM4_NVIC_PRIO);
    NVIC_ClearPendingIRQ(TIM4_IRQn);
    NVIC_EnableIRQ(TIM4_IRQn);
    TIM4->CR1 = TIM_CR1_URS | TIM_CR1_CEN;
}

void TIM4_IRQHandler(void)
{
    if ((TIM4->SR & TIM_SR_UIF) != 0u) {
        /* Atomic: a higher-priority ISR (EXTI0, TIM3, ...) that reads the time between
         * the two lines would see neither UIF nor the new count and be 65 ms early. */
        const uint32_t primask = __get_PRIMASK();
        __disable_irq();
        TIM4->SR = ~TIM_SR_UIF;       /* rc_w0: clear UIF only */
        s_overflows = s_overflows + 1u;
        __set_PRIMASK(primask);
    }
}

uint64_t ts_now_us64(void)
{
    const uint32_t primask = __get_PRIMASK();
    __disable_irq();
    uint32_t hi;
    uint16_t lo;
    bool uif;
    /* On hardware one pass is enough (IRQs are off). In Wokwi an ISR can still run inside
     * a PRIMASK section; a changed count then means CNT and UIF do not belong to hi. */
    do {
        hi = s_overflows;
        lo = (uint16_t)TIM4->CNT;
        uif = (TIM4->SR & TIM_SR_UIF) != 0u;
    } while (hi != s_overflows);
    __set_PRIMASK(primask);
    return ts_compose(hi, lo, uif);
}

uint32_t ts_now_us(void)
{
    return (uint32_t)ts_now_us64();
}

uint32_t ts_now_ms(void)
{
    return (uint32_t)(ts_now_us64() / 1000u);
}

void ts_delay_us(uint32_t us)
{
    const uint64_t end = ts_now_us64() + us;
    while (ts_now_us64() < end) {
    }
}
