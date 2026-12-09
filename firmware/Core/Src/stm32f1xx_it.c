/*
 * DualKey - stm32f1xx_it.c
 * Origin: own (structure follows STM32CubeMX-generated stm32f1xx_it.c).
 * Purpose: Cortex-M3 exception handlers. Peripheral ISRs live next to their
 *          register-level drivers in bsp/ (TIM3, TIM4, EXTI0/1, DMA1, USART1).
 */
#include "main.h"

void NMI_Handler(void)
{
    for (;;) {
    }
}

/* Faults: stop here; the IWDG (Step B) then resets the MCU and the next BOOT
 * frame reports IWDG, and servo_init() drives the bolt LOCKED again (NFR-7). */
void HardFault_Handler(void)
{
    for (;;) {
    }
}

void MemManage_Handler(void)
{
    for (;;) {
    }
}

void BusFault_Handler(void)
{
    for (;;) {
    }
}

void UsageFault_Handler(void)
{
    for (;;) {
    }
}

void SVC_Handler(void)
{
}

void DebugMon_Handler(void)
{
}

void PendSV_Handler(void)
{
}

/* HAL time base, 1 kHz, NVIC priority 0 (proposal 6.2.1). */
void SysTick_Handler(void)
{
    HAL_IncTick();
}
