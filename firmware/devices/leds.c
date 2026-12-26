/*
 * DualKey - leds.c
 * Origin: own (register-level through bsp/gpio).
 * Purpose: status LEDs, active high through 330 ohm (proposal 6.4).
 * Requirements: FR-7.
 */
#include "leds.h"

#include "gpio.h"

#define LED_RED_PIN   4u
#define LED_GREEN_PIN 5u

void leds_init(void)
{
    gpio_clr(GPIOB, LED_RED_PIN);
    gpio_clr(GPIOB, LED_GREEN_PIN);
    gpio_pin_cfg(GPIOB, LED_RED_PIN, GPIO_CFG_OUT_PP_2MHZ);
    gpio_pin_cfg(GPIOB, LED_GREEN_PIN, GPIO_CFG_OUT_PP_2MHZ);
}

void led_red(bool on)
{
    if (on) {
        gpio_set(GPIOB, LED_RED_PIN);
    } else {
        gpio_clr(GPIOB, LED_RED_PIN);
    }
}

void led_green(bool on)
{
    if (on) {
        gpio_set(GPIOB, LED_GREEN_PIN);
    } else {
        gpio_clr(GPIOB, LED_GREEN_PIN);
    }
}
