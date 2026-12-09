/*
 * DualKey - fake_irq.h
 * Origin: own.
 * Purpose: host fake of port_irq.h; tracks nesting so tests can prove every
 *          save has a matching restore and the state is restored, not forced.
 */
#ifndef DUALKEY_FAKE_IRQ_H
#define DUALKEY_FAKE_IRQ_H

#include <stdint.h>

extern uint32_t fake_irq_primask;     /* 1 = interrupts disabled */
extern int      fake_irq_depth;       /* current nesting depth   */
extern int      fake_irq_max_depth;
extern unsigned fake_irq_saves;

void fake_irq_reset(void);

#endif /* DUALKEY_FAKE_IRQ_H */
