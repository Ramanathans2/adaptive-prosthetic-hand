/**
 * @file    emg_quality.h
 * @module  EMG Processing (MOD-03): signal-quality checks
 * @brief   Per-sample fault flags derived from an acquisition record.
 *
 * What each flag can and cannot prove (details in SIGNAL_PROCESSING.md):
 *   HAL_STATUS   - the driver REPORTED a condition (e.g. DISCONNECTED). Only
 *                  as trustworthy as the driver's detection, which is TODO
 *                  for the real NPG Lite interface (EQ-2).
 *   CLIPPED      - raw counts at/beyond the configured clip limits. Shows the
 *                  ADC range was reached; does NOT identify the cause.
 *   NON_FINITE   - voltage is NaN/Inf: a software or driver fault.
 *   MISSING      - timestamps show samples were lost before this one.
 *   TIMESTAMP    - duplicate or out-of-order timestamp.
 *   FLATLINE     - value changed by <= epsilon for >= N consecutive samples.
 *                  Consistent with a stuck ADC, saturation, a disconnected
 *                  input held at a rail, OR a genuinely quiet signal with
 *                  coarse quantisation. It does NOT prove electrode lead-off.
 */
#ifndef EMG_QUALITY_H
#define EMG_QUALITY_H

#ifdef __cplusplus
extern "C" {
#endif

#include "emg/emg_acquisition.h"

#define EMG_QUALITY_HAL_STATUS  0x01u
#define EMG_QUALITY_CLIPPED     0x02u
#define EMG_QUALITY_NON_FINITE  0x04u
#define EMG_QUALITY_MISSING     0x08u
#define EMG_QUALITY_TIMESTAMP   0x10u
#define EMG_QUALITY_FLATLINE    0x20u

typedef struct {
    int32_t  clip_low_counts;     /**< counts <= this are CLIPPED (e.g. 0)                 */
    int32_t  clip_high_counts;    /**< counts >= this are CLIPPED (e.g. 2^bits - 1)        */
    float    flatline_epsilon;    /**< max |change| (in voltage_mv units) counted as "flat" */
    uint32_t flatline_samples;    /**< consecutive flat samples before FLATLINE (>= 2)      */
} emg_quality_config_t;

typedef struct {
    uint32_t hal_status;
    uint32_t clipped;
    uint32_t non_finite;
    uint32_t missing_events;
    uint32_t timestamp_faults;
    uint32_t flatline_samples;    /**< samples evaluated while FLATLINE was active */
} emg_quality_counters_t;

typedef struct {
    emg_quality_config_t   cfg;
    emg_quality_counters_t counters;
    float                  last_value;
    bool                   have_last;
    uint32_t               flat_run;  /**< consecutive samples within epsilon */
    bool                   initialized;
} emg_quality_t;

/** HAL_ERR_INVALID_ARG for NULL, clip_low >= clip_high, epsilon < 0 or non-finite, flatline_samples < 2. */
hal_status_t emg_quality_init(emg_quality_t *q, const emg_quality_config_t *cfg);

/** Evaluate one record; returns EMG_QUALITY_* flags (0 = no fault detected). */
uint8_t emg_quality_update(emg_quality_t *q, const emg_acq_record_t *rec);

/** Clear counters and the flat-line history; configuration is kept. */
void emg_quality_reset(emg_quality_t *q);

#ifdef __cplusplus
}
#endif

#endif /* EMG_QUALITY_H */
