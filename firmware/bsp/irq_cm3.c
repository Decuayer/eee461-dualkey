/*
 * DualKey - irq_cm3.c
 * Origin: own (CMSIS-Core intrinsics).
 * Purpose: target implementation of port_irq.h: PRIMASK save / restore.
 *          Restoring the saved value (instead of __enable_irq()) keeps nested
 *          critical sections and calls from ISRs correct.
 */
#include "port_irq.h"

#include "stm32f1xx.h"

uint32_t port_irq_save(void)
{
    const uint32_t primask = __get_PRIMASK();
    __disable_irq();
    return primask;
}

void port_irq_restore(uint32_t primask)
{
    __set_PRIMASK(primask);
}
