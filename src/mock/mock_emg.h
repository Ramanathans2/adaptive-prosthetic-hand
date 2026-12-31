/**
 * @file    mock_emg.h
 * @module  EMG (MOD-03): desktop mock driver API (part of MOD-01)
 * @brief   Deterministic SYNTHETIC EMG source for host testing.
 *
 * Scenario amplitudes are in an assumed amplified-ADC domain around a
 * 1650 mV mid-rail. They are NOT electrode-level microvolts and NOT a
 * verified model of the NPG Lite EMG output (EQ-2).
 * Timestamps follow the configured sampling rate (see mock_emg.c).
 * Docs: modules/emg_processing/README.md
 */

#ifndef MOCK_EMG_H
#define MOCK_EMG_H

#ifdef __cplusplus
extern "C" {
#endif

#include "hal/hal_emg.h"

typedef enum {
    MOCK_EMG_SCENARIO_RESTING     = 0, /**< 1650 mV + 15 mV sine (~8 Hz at 1 kHz), status OK */
    MOCK_EMG_SCENARIO_CONTRACTION = 1, /**< 1650 mV + 450 mV sine (~56 Hz at 1 kHz), status OK */
    MOCK_EMG_SCENARIO_NOISE       = 2, /**< 1650 mV + 800 mV sine (50 Hz at 1 kHz), status OK */
    MOCK_EMG_SCENARIO_INTERRUPTED = 3, /**< 0 mV, status DISCONNECTED (as REPORTED by a driver) */
    MOCK_EMG_SCENARIO_SATURATED   = 4  /**< 3300 mV / 4095 counts, status NOISE_SATURATED */
} mock_emg_scenario_t;

/**
 * @brief Configuration for mock EMG signal generation
 */
typedef struct {
    mock_emg_scenario_t scenario;
    float baseline_offset_mv;    /**< DC offset voltage (nominally 1650 mV for mid-rail 3.3V) */
    float amplitude_mv;          /**< AC signal amplitude */
    float noise_amplitude_mv;    /**< Superimposed noise amplitude */
    uint32_t frequency_hz;       /**< Main oscillation frequency in Hz */
} mock_emg_config_t;

/* Mock interface registration & scenario controls */
const hal_emg_interface_t* mock_emg_get_interface(void);
hal_status_t mock_emg_set_scenario(mock_emg_scenario_t scenario);
hal_status_t mock_emg_set_custom_config(const mock_emg_config_t *config);
/** Next read returns exactly these values; the timestamp is assigned at read time from the sample index. */
hal_status_t mock_emg_inject_sample(int32_t raw_counts, float voltage_mv, emg_status_t status);
/** Test-only: advance the sample index by `count` without producing samples (simulated sample loss -> timestamp gap). */
hal_status_t mock_emg_skip_samples(uint32_t count);
void mock_emg_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* MOCK_EMG_H */
