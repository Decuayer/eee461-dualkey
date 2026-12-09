/*
 * DualKey - supply_mon.c
 * Origin: own.
 * Purpose: 5 V rail conversion, see supply_mon.h.
 * Requirements: FR-13.
 */
#include "supply_mon.h"

uint32_t supply_raw_to_mv(uint32_t raw)
{
    if (raw > SUPPLY_ADC_FULL_SCALE) {
        raw = SUPPLY_ADC_FULL_SCALE;
    }
    return (raw * SUPPLY_MV_FULL_SCALE + (SUPPLY_ADC_FULL_SCALE / 2u)) / SUPPLY_ADC_FULL_SCALE;
}
