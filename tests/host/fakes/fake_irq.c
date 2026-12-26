/*
 * DualKey - fake_irq.c
 * Origin: own.
 * Purpose: host implementation of port_irq.h (see fake_irq.h).
 */
#include "fake_irq.h"

#include "port_irq.h"

uint32_t fake_irq_primask;
int      fake_irq_depth;
int      fake_irq_max_depth;
unsigned fake_irq_saves;

void fake_irq_reset(void)
{
    fake_irq_primask = 0u;
    fake_irq_depth = 0;
    fake_irq_max_depth = 0;
    fake_irq_saves = 0u;
}

uint32_t port_irq_save(void)
{
    const uint32_t prev = fake_irq_primask;
    fake_irq_primask = 1u;
    fake_irq_depth++;
    fake_irq_saves++;
    if (fake_irq_depth > fake_irq_max_depth) {
        fake_irq_max_depth = fake_irq_depth;
    }
    return prev;
}

void port_irq_restore(uint32_t primask)
{
    fake_irq_depth--;
    fake_irq_primask = primask;
}
