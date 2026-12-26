/*
 * DualKey - gpio.h
 * Origin: own.
 * Purpose: register-level GPIO helpers: port clocks, pin mode nibble (CRL/CRH),
 *          PC13 heartbeat LED. No HAL_GPIO_* (proposal 5.2).
 * Requirements: proposal 6.2.1 pin map.
 */
#ifndef DUALKEY_BSP_GPIO_H
#define DUALKEY_BSP_GPIO_H

#include <stdint.h>

#include "stm32f1xx.h"

/* RM0008 9.2.1/9.2.2 GPIOx_CRL/CRH: 4 bits per pin = CNF[1:0] MODE[1:0].
 * MODE 00 input, 10 output 2 MHz. Input CNF: 00 analog, 01 floating, 10 pull-up/down
 * (direction chosen by ODR). Output CNF: 00 push-pull, 01 open-drain,
 * 10 AF push-pull, 11 AF open-drain. */
#define GPIO_CFG_ANALOG        0x0u
#define GPIO_CFG_IN_FLOAT      0x4u
#define GPIO_CFG_IN_PULL       0x8u   /* + ODR bit = 1 for pull-up */
#define GPIO_CFG_OUT_PP_2MHZ   0x2u
#define GPIO_CFG_OUT_OD_2MHZ   0x6u
#define GPIO_CFG_AF_PP_2MHZ    0xAu
#define GPIO_CFG_AF_OD_2MHZ    0xEu

/* Enable the GPIOA/B/C and AFIO clocks (RCC_APB2ENR). */
void gpio_clocks_init(void);

/* Set the 4-bit mode of one pin (0..15). Init-time only (read-modify-write). */
void gpio_pin_cfg(GPIO_TypeDef *port, uint32_t pin, uint32_t cfg);

/* Atomic set/reset through BSRR (RM0008 9.2.5). */
static inline void gpio_set(GPIO_TypeDef *port, uint32_t pin)
{
    port->BSRR = (1uL << pin);
}

static inline void gpio_clr(GPIO_TypeDef *port, uint32_t pin)
{
    port->BSRR = (1uL << (pin + 16u));
}

static inline uint32_t gpio_read(const GPIO_TypeDef *port, uint32_t pin)
{
    return (port->IDR >> pin) & 1u;
}

void gpio_heartbeat_init(void);
void gpio_heartbeat_toggle(void);

#endif /* DUALKEY_BSP_GPIO_H */
