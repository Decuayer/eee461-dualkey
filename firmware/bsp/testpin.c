/*
 * DualKey - testpin.c
 * Origin: own (register-level).
 * Purpose: configure the PB3 timing test pin (see testpin.h).
 * Requirements: T-3, T-7, T-15.
 */
#include "testpin.h"

#include "gpio.h"

void testpin_init(void)
{
    gpio_clr(GPIOB, 3u);
    gpio_pin_cfg(GPIOB, 3u, GPIO_CFG_OUT_PP_2MHZ);
}
