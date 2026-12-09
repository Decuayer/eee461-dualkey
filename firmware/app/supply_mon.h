/*
 * DualKey - supply_mon.h
 * Origin: own.
 * Purpose: 5 V rail conversion (fixed point, no float). The 0.1 V hysteresis
 *          warning state machine is added in Step D.
 * Requirements: FR-13 (warn below 4.5 V +-0.1 V), T-14.
 *
 * V5 = 2 x raw x 3.3 V / 4095 (10k/10k divider, 12-bit ADC, VDDA = 3.3 V).
 * In mV: raw x 6600 / 4095, rounded. raw <= 4095 so raw x 6600 < 2^32: no overflow.
 */
#ifndef DUALKEY_SUPPLY_MON_H
#define DUALKEY_SUPPLY_MON_H

#include <stdint.h>

#define SUPPLY_ADC_FULL_SCALE 4095u
#define SUPPLY_MV_FULL_SCALE  6600u   /* 2 x 3300 mV */

uint32_t supply_raw_to_mv(uint32_t raw);

#endif /* DUALKEY_SUPPLY_MON_H */
