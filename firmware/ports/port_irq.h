/*
 * DualKey - port_irq.h
 * Origin: own.
 * Purpose: nestable critical section for app/ code (target: bsp/irq_cm3.c saves
 *          and restores PRIMASK; host: tests/host/fakes/fake_irq.c).
 *          Never "blindly" re-enable interrupts: always restore the saved state.
 */
#ifndef DUALKEY_PORT_IRQ_H
#define DUALKEY_PORT_IRQ_H

#include <stdint.h>

/* Disable interrupts and return the previous PRIMASK. */
uint32_t port_irq_save(void);
/* Restore the PRIMASK returned by port_irq_save(). */
void port_irq_restore(uint32_t primask);

#endif /* DUALKEY_PORT_IRQ_H */
