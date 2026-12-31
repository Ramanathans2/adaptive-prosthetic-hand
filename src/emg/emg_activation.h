/**
 * @file  emg_activation.h
 * @brief EMG calibration and muscle-activation detection (MOD-04).
 *
 * Input: the envelope from emg_pipeline, once per control tick.
 * 1. Calibration learns the resting level while the user relaxes.
 * 2. Two thresholds (on above off) and a debounce time decide "contracting".
 * `onset` is true for exactly one tick per contraction; the hand uses it as a
 * button press, so holding the muscle never repeats a command.
 */
#ifndef EMG_ACTIVATION_H
#define EMG_ACTIVATION_H

#ifdef __cplusplus
extern "C" {
#endif

#include "hal/hal_common.h"

typedef struct {
    uint32_t settle_ticks;       /**< ignored at start while the filters settle        */
    uint32_t calibration_ticks;  /**< ticks averaged for the resting level              */
    float    on_sigma;           /**< on = rest + max(on_sigma * deviation, min_delta)   */
    float    min_delta;          /**< smallest rise that counts, in envelope units (mV)  */
    float    off_ratio;          /**< off = rest + off_ratio * (on - rest), 0..1         */
    float    max_rest_deviation; /**< calibration is repeated if the rest is less steady */
    uint32_t debounce_ticks;     /**< ticks above/below before the state changes         */
    uint32_t max_invalid_ticks;  /**< invalid ticks in a row before signal_lost          */
} emg_activation_config_t;

typedef struct {
    bool  calibrated, active, onset, signal_lost;
    float rest_level, on_level, off_level;
    uint32_t calibration_retries;
} emg_activation_output_t;

typedef struct {
    emg_activation_config_t cfg;
    emg_activation_output_t out;
    uint32_t ticks, change_ticks, invalid_ticks;
    float sum, sum_sq;
    bool initialized;
} emg_activation_t;

hal_status_t emg_activation_default_config(emg_activation_config_t *cfg); /**< for a 100 Hz tick */
hal_status_t emg_activation_init(emg_activation_t *a, const emg_activation_config_t *cfg);
/** Feed one envelope value. valid = false when no usable sample arrived in this tick. */
hal_status_t emg_activation_update(emg_activation_t *a, float envelope, bool valid, emg_activation_output_t *out);

#ifdef __cplusplus
}
#endif
#endif
