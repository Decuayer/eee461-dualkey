/*
 * DualKey - adc1.h
 * Origin: own.
 * Purpose: ADC1 channel 9 (PB1) single conversions for the 5 V monitor.
 * Requirements: FR-13, T-14.
 */
#ifndef DUALKEY_ADC1_H
#define DUALKEY_ADC1_H

#include <stdbool.h>
#include <stdint.h>

/* Needs ts_tim4_init() first (t_STAB wait). Returns false if calibration timed out. */
bool adc1_init(void);

/* Average of n (1..16) conversions, 12-bit result. False on EOC timeout. */
bool adc1_read_avg(uint8_t n, uint16_t *raw);

#endif /* DUALKEY_ADC1_H */
