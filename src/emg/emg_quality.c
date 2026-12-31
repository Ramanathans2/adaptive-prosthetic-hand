/**
 * @file    emg_quality.c
 * @module  EMG Processing (MOD-03): signal-quality checks
 * @brief   See include/emg/emg_quality.h for what each flag can and cannot prove.
 */
#include "emg/emg_quality.h"
#include <math.h>
#include <string.h>

hal_status_t emg_quality_init(emg_quality_t *q, const emg_quality_config_t *cfg) {
    if (!q || !cfg) return HAL_ERR_INVALID_ARG;
    if (cfg->clip_low_counts >= cfg->clip_high_counts) return HAL_ERR_INVALID_ARG;
    if (!isfinite(cfg->flatline_epsilon) || cfg->flatline_epsilon < 0.0f) return HAL_ERR_INVALID_ARG;
    if (cfg->flatline_samples < 2) return HAL_ERR_INVALID_ARG;
    memset(q, 0, sizeof(*q));
    q->cfg = *cfg;
    q->initialized = true;
    return HAL_OK;
}

void emg_quality_reset(emg_quality_t *q) {
    if (!q || !q->initialized) return;
    memset(&q->counters, 0, sizeof(q->counters));
    q->have_last = false;
    q->flat_run = 0;
}

uint8_t emg_quality_update(emg_quality_t *q, const emg_acq_record_t *rec) {
    if (!q || !q->initialized || !rec) return 0;
    uint8_t f = 0;

    if (rec->flags & EMG_ACQ_FLAG_STATUS_NOT_OK) { f |= EMG_QUALITY_HAL_STATUS; q->counters.hal_status++; }
    if (rec->sample.raw_counts <= q->cfg.clip_low_counts || rec->sample.raw_counts >= q->cfg.clip_high_counts) {
        f |= EMG_QUALITY_CLIPPED; q->counters.clipped++;
    }
    if (rec->flags & EMG_ACQ_FLAG_GAP_BEFORE) { f |= EMG_QUALITY_MISSING; q->counters.missing_events++; }
    if (rec->flags & (EMG_ACQ_FLAG_DUPLICATE_TS | EMG_ACQ_FLAG_OUT_OF_ORDER_TS)) {
        f |= EMG_QUALITY_TIMESTAMP; q->counters.timestamp_faults++;
    }

    float v = rec->sample.voltage_mv;
    if (!isfinite(v)) {
        f |= EMG_QUALITY_NON_FINITE; q->counters.non_finite++;
        q->flat_run = 0;            /* a NaN breaks any flat run */
        q->have_last = false;
        return f;
    }
    if (q->have_last && fabsf(v - q->last_value) <= q->cfg.flatline_epsilon) {
        q->flat_run++;
    } else {
        q->flat_run = 1;           /* this sample starts a new run */
    }
    q->last_value = v;
    q->have_last = true;
    if (q->flat_run >= q->cfg.flatline_samples) { f |= EMG_QUALITY_FLATLINE; q->counters.flatline_samples++; }
    return f;
}
