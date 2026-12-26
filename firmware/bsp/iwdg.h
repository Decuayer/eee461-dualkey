/*
 * DualKey - iwdg.h
 * Origin: own.
 * Purpose: independent watchdog, 1.0 s timeout, refreshed once per main-loop pass.
 * Requirements: NFR-6 (recovery after a hang, reset < 2 s), NFR-7, T-19.
 */
#ifndef DUALKEY_IWDG_H
#define DUALKEY_IWDG_H

void iwdg_init(void);
void iwdg_refresh(void);

#endif /* DUALKEY_IWDG_H */
