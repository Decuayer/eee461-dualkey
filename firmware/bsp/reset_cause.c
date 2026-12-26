/*
 * DualKey - reset_cause.c
 * Origin: own (register-level, CMSIS stm32f103xb.h).
 * Purpose: decode RCC_CSR reset flags for the BOOT frame, then clear them.
 * Requirements: NFR-6 (T-19: IWDG reset logged), NFR-7 (T-20).
 *
 * RM0008 7.3.10 RCC_CSR: LPWRRSTF(31) WWDGRSTF(30) IWDGRSTF(29) SFTRSTF(28)
 * PORRSTF(27) PINRSTF(26); RMVF(24) clears all of them. The flags are sticky
 * and several can be set at once: an internal reset (POR, IWDG, software)
 * also drives the NRST pin low, so PINRSTF is set together with the real
 * cause. We therefore report the most specific flag first and PIN last.
 */
#include "port_reset.h"

#include "stm32f1xx.h"

port_reset_cause_t port_reset_cause_read_and_clear(void)
{
    const uint32_t csr = RCC->CSR;
    port_reset_cause_t cause;

    if ((csr & RCC_CSR_LPWRRSTF) != 0u) {
        cause = PORT_RESET_LPWR;
    } else if ((csr & RCC_CSR_WWDGRSTF) != 0u) {
        cause = PORT_RESET_WWDG;
    } else if ((csr & RCC_CSR_IWDGRSTF) != 0u) {
        cause = PORT_RESET_IWDG;
    } else if ((csr & RCC_CSR_SFTRSTF) != 0u) {
        cause = PORT_RESET_SFT;
    } else if ((csr & RCC_CSR_PORRSTF) != 0u) {
        cause = PORT_RESET_POR;
    } else if ((csr & RCC_CSR_PINRSTF) != 0u) {
        cause = PORT_RESET_PIN;
    } else {
        cause = PORT_RESET_UNKNOWN;
    }

    RCC->CSR |= RCC_CSR_RMVF;   /* clear all reset flags for the next boot */
    return cause;
}
