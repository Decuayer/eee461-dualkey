/*
 * DualKey - test_supply_mon.c
 * Origin: own.
 * Purpose: host tests for the 5 V conversion and warning hysteresis in app/supply_mon.c.
 * Requirements: FR-13, T-14.
 */
#include "check.h"
#include "supply_mon.h"

int main(void)
{
    CHECK(supply_raw_to_mv(0u) == 0u);
    CHECK(supply_raw_to_mv(4095u) == 6600u);
    CHECK(supply_raw_to_mv(5000u) == 6600u);          /* clamped */
    CHECK(supply_raw_to_mv(3102u) == 5000u);          /* 4999.56 mV rounds to 5.000 V */
    CHECK(supply_raw_to_mv(2792u) == 4500u);          /* warning threshold */
    /* monotonic and 1 LSB = 1.6 mV, well inside the +-0.1 V tolerance */
    for (uint32_t r = 1u; r <= 4095u; r++) {
        const uint32_t a = supply_raw_to_mv(r - 1u);
        const uint32_t b = supply_raw_to_mv(r);
        CHECK(b >= a && (b - a) <= 2u);
    }

    /* hysteresis: low below 4.50 V, ok again only above 4.60 V, each edge once */
    bool low = false;
    CHECK(supply_update(&low, 5000u) == SUPPLY_NO_CHANGE && !low);
    CHECK(supply_update(&low, 4500u) == SUPPLY_NO_CHANGE && !low);
    CHECK(supply_update(&low, 4499u) == SUPPLY_WENT_LOW && low);
    CHECK(supply_update(&low, 4400u) == SUPPLY_NO_CHANGE && low);
    CHECK(supply_update(&low, 4600u) == SUPPLY_NO_CHANGE && low);
    CHECK(supply_update(&low, 4601u) == SUPPLY_RECOVERED && !low);
    unsigned edges = 0u;
    for (unsigned i = 0u; i < 100u; i++) {             /* noise of +-40 mV around 4.55 V */
        edges += (supply_update(&low, 4550u + ((i % 2u) * 80u) - 40u) != SUPPLY_NO_CHANGE);
    }
    CHECK(edges == 0u);
    return CHECK_DONE();
}
