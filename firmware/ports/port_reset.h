/*
 * DualKey - port_reset.h
 * Origin: own.
 * Purpose: reset-cause interface (target: bsp/reset_cause.c reads RCC_CSR).
 * Requirements: NFR-6 / NFR-7 (BOOT frame with reset cause, T-19, T-20).
 */
#ifndef DUALKEY_PORT_RESET_H
#define DUALKEY_PORT_RESET_H

typedef enum {
    PORT_RESET_UNKNOWN = 0,
    PORT_RESET_POR,
    PORT_RESET_PIN,
    PORT_RESET_SFT,
    PORT_RESET_IWDG,
    PORT_RESET_WWDG,
    PORT_RESET_LPWR
} port_reset_cause_t;

/* Read the latched reset flags once, then clear them (RCC_CSR.RMVF). */
port_reset_cause_t port_reset_cause_read_and_clear(void);

#endif /* DUALKEY_PORT_RESET_H */
