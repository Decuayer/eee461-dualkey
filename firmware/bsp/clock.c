/*
 * DualKey - clock.c
 * Origin: own (register-level, CMSIS stm32f103xb.h).
 * Purpose: runtime check of the clock tree set up by SystemClock_Config().
 *          PSC 71 -> 1 MHz (TIM1/2/4) and PSC 7199 -> 10 kHz (TIM3) are only
 *          correct if every timer kernel clock is 72 MHz.
 * Requirements: FR-2 (10 ms +-1 %), FR-4 (servo pulse +-10 us), FR-7 (tones), T-3, T-5, T-8.
 *
 * RM0008 section 7.2 (clock tree, Fig. 8): "the timer clock frequencies are
 * automatically set: if the APB prescaler is 1, x1; otherwise x2". With
 * APB1 = HCLK/2 = 36 MHz, TIM2/3/4 therefore run at 72 MHz.
 */
#include "clock.h"

#include "config.h"
#include "stm32f1xx.h"

/* RM0008 7.3.2 RCC_CFGR.HPRE: 0xxx = /1, 1000 = /2 ... 1111 = /512 */
static uint32_t ahb_shift(uint32_t hpre)
{
    static const uint8_t shift[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 6, 7, 8, 9 };
    return shift[hpre & 0x0Fu];
}

/* RM0008 7.3.2 RCC_CFGR.PPREx: 0xx = /1, 100 = /2, 101 = /4, 110 = /8, 111 = /16 */
static uint32_t apb_shift(uint32_t ppre)
{
    static const uint8_t shift[8] = { 0, 0, 0, 0, 1, 2, 3, 4 };
    return shift[ppre & 0x07u];
}

static uint32_t sysclk_hz(void)
{
    const uint32_t cfgr = RCC->CFGR;
    const uint32_t sws = (cfgr & RCC_CFGR_SWS) >> RCC_CFGR_SWS_Pos;
    if (sws == 0u) {
        return 8000000u;                     /* HSI */
    }
    if (sws == 1u) {
        return CFG_HSE_HZ;                   /* HSE */
    }
    /* PLL: RM0008 7.3.2 PLLMUL 0000 = x2 ... 1110 = x16 */
    const uint32_t mul = ((cfgr & RCC_CFGR_PLLMULL) >> RCC_CFGR_PLLMULL_Pos) + 2u;
    uint32_t src;
    if ((cfgr & RCC_CFGR_PLLSRC) == 0u) {
        src = 8000000u / 2u;                 /* HSI/2 */
    } else if ((cfgr & RCC_CFGR_PLLXTPRE) != 0u) {
        src = CFG_HSE_HZ / 2u;
    } else {
        src = CFG_HSE_HZ;
    }
    return src * ((mul > 16u) ? 16u : mul);
}

uint32_t clock_hclk_hz(void)
{
    return sysclk_hz() >> ahb_shift((RCC->CFGR & RCC_CFGR_HPRE) >> RCC_CFGR_HPRE_Pos);
}

static uint32_t tim_clock(uint32_t ppre)
{
    const uint32_t s = apb_shift(ppre);
    const uint32_t pclk = clock_hclk_hz() >> s;
    return (s == 0u) ? pclk : (2u * pclk);   /* RM0008 7.2 x2 rule */
}

uint32_t clock_tim_apb1_hz(void)
{
    return tim_clock((RCC->CFGR & RCC_CFGR_PPRE1) >> RCC_CFGR_PPRE1_Pos);
}

uint32_t clock_tim_apb2_hz(void)
{
    return tim_clock((RCC->CFGR & RCC_CFGR_PPRE2) >> RCC_CFGR_PPRE2_Pos);
}

bool clock_verify(void)
{
    return (clock_hclk_hz() == CFG_SYSCLK_HZ) &&
           (clock_tim_apb1_hz() == CFG_TIM_APB1_HZ) &&
           (clock_tim_apb2_hz() == CFG_TIM_APB2_HZ) &&
           (SystemCoreClock == CFG_SYSCLK_HZ);
}
