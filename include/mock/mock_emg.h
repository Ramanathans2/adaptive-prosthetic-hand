/**
 * @file mock_emg.h
 * @brief Desktop mock adapter for EMG acquisition interface
 * 
 * Generates deterministic synthetic waveforms for resting, contraction,
 * powerline noise, electrode lead-off, and fatigue scenarios.
 */

#ifndef MOCK_EMG_H
#define MOCK_EMG_H

#ifdef __cplusplus
extern "C" {
#endif

#include "hal/hal_emg.h"

typedef enum {
    MOCK_EMG_SCENARIO_RESTING     = 0, /**< Baseline resting noise (~10-20 uV RMS) */
    MOCK_EMG_SCENARIO_CONTRACTION = 1, /**< Isometric muscle contraction burst (~200-500 uV) */
    MOCK_EMG_SCENARIO_NOISE       = 2, /**< Heavy 50/60 Hz powerline mains hum + motion artifacts */
    MOCK_EMG_SCENARIO_INTERRUPTED = 3, /**< Lead-off / open circuit (0V or floating) */
    MOCK_EMG_SCENARIO_SATURATED   = 4  /**< Rail saturation (rail-to-rail voltage) */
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
hal_status_t mock_emg_inject_sample(int32_t raw_counts, float voltage_mv, emg_status_t status);
void mock_emg_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* MOCK_EMG_H */
