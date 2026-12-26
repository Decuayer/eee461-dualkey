/*
 * DualKey - gpio.c
 * Origin: own (register-level, CMSIS stm32f103xb.h; no HAL_GPIO_*).
 * Purpose: GPIO clocks, pin mode helper, PC13 heartbeat LED (active low).
 * Requirements: proposal 6.2.1 (PC13 push-pull 2 MHz).
 */
#include "gpio.h"

void gpio_clocks_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPBEN | RCC_APB2ENR_IOPCEN |
                    RCC_APB2ENR_AFIOEN;
    (void)RCC->APB2ENR;   /* read back: clocks are running before the first access */
}

void gpio_pin_cfg(GPIO_TypeDef *port, uint32_t pin, uint32_t cfg)
{
    volatile uint32_t *reg = (pin < 8u) ? &port->CRL : &port->CRH;
    const uint32_t shift = (pin & 7u) * 4u;
    uint32_t v = *reg;
    v &= ~(0xFuL << shift);
    v |= (cfg & 0xFu) << shift;
    *reg = v;
}

void gpio_heartbeat_init(void)
{
    gpio_clocks_init();
    gpio_set(GPIOC, 13u);                         /* LED off (active low) before driving */
    gpio_pin_cfg(GPIOC, 13u, GPIO_CFG_OUT_PP_2MHZ);
}

void gpio_heartbeat_toggle(void)
{
    if ((GPIOC->ODR & GPIO_ODR_ODR13) != 0u) {
        gpio_clr(GPIOC, 13u);
    } else {
        gpio_set(GPIOC, 13u);
    }
}
