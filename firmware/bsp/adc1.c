/*
 * DualKey - adc1.c
 * Origin: own (register-level, CMSIS stm32f103xb.h; no HAL_ADC_*).
 * Purpose: ADC1, channel 9 on PB1, software trigger, 239.5-cycle sampling.
 * Requirements: FR-13 (1 Hz sampling, 8-sample average), T-14.
 *
 * RM0008 7.3.2 RCC_CFGR.ADCPRE = 10 -> PCLK2 / 6 = 12 MHz (max 14 MHz).
 * RM0008 11.3.1: setting ADON the first time wakes the ADC; wait t_STAB (1 us,
 * datasheet) before converting. 11.4: calibrate after power-up: RSTCAL then CAL,
 * each cleared by hardware. 11.12.5 SMPR2.SMP9 = 111 -> 239.5 cycles, so one
 * conversion = (239.5 + 12.5) / 12 MHz = 21 us; 8 conversions = 168 us.
 * 11.12.3: EXTSEL = 111 (SWSTART) + EXTTRIG, start with CR2.SWSTART; EOC is
 * cleared by reading DR. PB1 analog input: CNF = 00, MODE = 00.
 * Every wait is bounded: Wokwi models ADC1 only partially, a hang must not
 * stop the main loop (IWDG would reset it on hardware).
 */
#include "adc1.h"

#include "gpio.h"
#include "stm32f1xx.h"
#include "ts_tim4.h"

#define ADC_CH_5V        9u
#define ADC_WAIT_US      1000u    /* >> 21 us conversion, >> calibration time */

static bool wait_clear(const volatile uint32_t *reg, uint32_t mask)
{
    const uint32_t t0 = ts_now_us();
    while ((*reg & mask) != 0u) {
        if ((uint32_t)(ts_now_us() - t0) > ADC_WAIT_US) {
            return false;
        }
    }
    return true;
}

bool adc1_init(void)
{
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_ADCPRE) | RCC_CFGR_ADCPRE_DIV6;
    RCC->APB2ENR |= RCC_APB2ENR_ADC1EN | RCC_APB2ENR_IOPBEN;
    (void)RCC->APB2ENR;
    gpio_pin_cfg(GPIOB, 1u, GPIO_CFG_ANALOG);

    ADC1->CR1 = 0u;                                   /* independent, no scan */
    ADC1->SMPR2 = (7uL << ADC_SMPR2_SMP9_Pos);
    ADC1->SQR1 = 0u;                                  /* L = 0: one conversion */
    ADC1->SQR3 = ADC_CH_5V;
    ADC1->CR2 = ADC_CR2_EXTSEL | ADC_CR2_EXTTRIG | ADC_CR2_ADON;  /* power up */
    ts_delay_us(2u);                                  /* t_STAB = 1 us */

    ADC1->CR2 |= ADC_CR2_RSTCAL;
    if (!wait_clear(&ADC1->CR2, ADC_CR2_RSTCAL)) {
        return false;
    }
    ADC1->CR2 |= ADC_CR2_CAL;
    return wait_clear(&ADC1->CR2, ADC_CR2_CAL);
}

bool adc1_read_avg(uint8_t n, uint16_t *raw)
{
    if ((n == 0u) || (n > 16u)) {
        return false;
    }
    uint32_t sum = 0u;
    for (uint8_t i = 0u; i < n; i++) {
        ADC1->CR2 |= ADC_CR2_SWSTART;
        const uint32_t t0 = ts_now_us();
        while ((ADC1->SR & ADC_SR_EOC) == 0u) {
            if ((uint32_t)(ts_now_us() - t0) > ADC_WAIT_US) {
                return false;
            }
        }
        sum += ADC1->DR & 0x0FFFu;                    /* reading DR clears EOC */
    }
    *raw = (uint16_t)((sum + (n / 2u)) / n);
    return true;
}
