/*
 * DualKey - afio.h
 * Origin: own.
 * Purpose: AFIO remap: JTAG off / SWD on, frees PB3 (test pin) and PB4 (red LED).
 * Requirements: proposal 6.2.1 (SWJ_CFG = 010).
 */
#ifndef DUALKEY_BSP_AFIO_H
#define DUALKEY_BSP_AFIO_H

/* Must run before PB3/PB4 are configured. Keeps SWD (PA13/PA14) for ST-LINK. */
void afio_init(void);

#endif /* DUALKEY_BSP_AFIO_H */
