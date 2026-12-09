/*
 * DualKey - time_base.c
 * Origin: own.
 * Purpose: Step A backend of port_time.h using the HAL SysTick counter (1 kHz).
 *          Replaced by the TIM4-based 32-bit time in Step B.
 */
#include "main.h"
#include "port_time.h"

uint32_t port_time_ms(void)
{
    return HAL_GetTick();
}
