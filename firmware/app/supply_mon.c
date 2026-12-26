/*
 * DualKey - supply_mon.c
 * Origin: own.
 * Purpose: 5 V rail conversion and low-supply warning, see supply_mon.h.
 * Requirements: FR-13.
 */
#include "supply_mon.h"

#include "config.h"

uint32_t supply_raw_to_mv(uint32_t raw)
{
    if (raw > SUPPLY_ADC_FULL_SCALE) {
        raw = SUPPLY_ADC_FULL_SCALE;
    }
    return (raw * SUPPLY_MV_FULL_SCALE + (SUPPLY_ADC_FULL_SCALE / 2u)) / SUPPLY_ADC_FULL_SCALE;
}

supply_edge_t supply_update(bool *low, uint32_t mv)
{
    if (!*low && (mv < CFG_VLOW_WARN_MV)) {
        *low = true;
        return SUPPLY_WENT_LOW;
    }
    if (*low && (mv > (CFG_VLOW_WARN_MV + CFG_VLOW_HYST_MV))) {
        *low = false;
        return SUPPLY_RECOVERED;
    }
    return SUPPLY_NO_CHANGE;
}
