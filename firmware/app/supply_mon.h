/*
 * DualKey - supply_mon.h
 * Origin: own.
 * Purpose: 5 V rail conversion (fixed point, no float) and the low-supply warning with
 *          0.1 V hysteresis.
 * Requirements: FR-13 (warn below 4.5 V +-0.1 V), T-14.
 *
 * V5 = 2 x raw x 3.3 V / 4095 (10k/10k divider, 12-bit ADC, VDDA = 3.3 V).
 * In mV: raw x 6600 / 4095, rounded. raw <= 4095 so raw x 6600 < 2^32: no overflow.
 */
#ifndef DUALKEY_SUPPLY_MON_H
#define DUALKEY_SUPPLY_MON_H

#include <stdbool.h>
#include <stdint.h>

#define SUPPLY_ADC_FULL_SCALE 4095u
#define SUPPLY_MV_FULL_SCALE  6600u   /* 2 x 3300 mV */

uint32_t supply_raw_to_mv(uint32_t raw);

typedef enum {
    SUPPLY_NO_CHANGE = 0,
    SUPPLY_WENT_LOW,      /* below CFG_VLOW_WARN_MV (4.5 V)                   */
    SUPPLY_RECOVERED,     /* above CFG_VLOW_WARN_MV + CFG_VLOW_HYST_MV (4.6 V) */
} supply_edge_t;

/* One call per measurement. *low is the state kept by the caller (start: false), so a
 * rail that is already low at boot is reported by the first measurement. Each crossing
 * is reported once; a value between 4.5 V and 4.6 V never changes the state. */
supply_edge_t supply_update(bool *low, uint32_t mv);

#endif /* DUALKEY_SUPPLY_MON_H */
