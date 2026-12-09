/*
 * DualKey - gpio.c
 * Origin: own (register-level, CMSIS stm32f103xb.h; no HAL_GPIO_*).
 * Purpose: PC13 heartbeat LED (Blue Pill on-board LED, active low).
 * Requirements: proposal 6.2.1 (PC13 push-pull 2 MHz).
 *
 * RM0008 9.2.2 GPIOx_CRH: for pin 13, MODE13 = bits 21:20, CNF13 = bits 23:22.
 * Output push-pull 2 MHz: MODE = 10, CNF = 00.
 * RM0008 9.2.5 GPIOx_BSRR: atomic set (BSy) / reset (BRy), no read-modify-write.
 */
#include "gpio.h"

#include "stm32f1xx.h"

void gpio_heartbeat_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPCEN;
    (void)RCC->APB2ENR;                       /* read back: clock is active before access */

    GPIOC->BSRR = GPIO_BSRR_BS13;             /* LED off (active low) before driving */
    uint32_t crh = GPIOC->CRH;
    crh &= ~(GPIO_CRH_MODE13 | GPIO_CRH_CNF13);
    crh |= GPIO_CRH_MODE13_1;                 /* MODE13 = 10: output 2 MHz, CNF13 = 00: push-pull */
    GPIOC->CRH = crh;
}

void gpio_heartbeat_toggle(void)
{
    if ((GPIOC->ODR & GPIO_ODR_ODR13) != 0u) {
        GPIOC->BSRR = GPIO_BSRR_BR13;
    } else {
        GPIOC->BSRR = GPIO_BSRR_BS13;
    }
}
