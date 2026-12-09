/*
 * DualKey - gpio.h
 * Origin: own.
 * Purpose: register-level GPIO helpers (Step A: PC13 heartbeat LED only;
 *          keypad, LEDs, test pin PB3 follow in Step B after the AFIO remap).
 */
#ifndef DUALKEY_BSP_GPIO_H
#define DUALKEY_BSP_GPIO_H

void gpio_heartbeat_init(void);
void gpio_heartbeat_toggle(void);

#endif /* DUALKEY_BSP_GPIO_H */
