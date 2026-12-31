/**
 * @file    emg_acquisition.c
 * @module  EMG Processing (MOD-03): acquisition layer
 * @brief   HAL-based sample acquisition, validation and ring buffering.
 *          See include/emg/emg_acquisition.h for the contract.
 *
 * Timing check per sample (period T = 1e6 / sampling_rate_hz microseconds,
 * tolerance tol, interval dt = t_now - t_prev):
 *   dt == 0                 -> DUPLICATE_TS
 *   t_now < t_prev          -> OUT_OF_ORDER_TS
 *   dt > (1 + tol) * T      -> GAP_BEFORE, missing_before = round(dt / T) - 1
 *   0 < dt < (1 - tol) * T  -> EARLY
 * The reference timestamp only advances on in-order samples, so a single
 * out-of-order sample cannot hide a later gap.
 *
 * Backward discontinuity recovery (audit D-B): a timer restart or wrap makes
 * every later timestamp "earlier" than the reference. Backward samples are
 * always flagged OUT_OF_ORDER (not usable). When `resync_samples` of them
 * arrive consecutively AND each is one period (+/- tol) after the previous
 * one, the reference is re-anchored to the last of them (flag RESYNC,
 * stats.timestamp_resyncs++). An in-order or duplicate sample cancels a
 * pending recovery. Samples lost across the discontinuity cannot be
 * estimated from timestamps and are NOT added to missing_estimated.
 * Acquisition indices are unaffected (they count reads, not time).
 *
 * Docs: modules/emg_processing/README.md
 */
#include "emg/emg_acquisition.h"
#include <math.h>
#include <string.h>

hal_status_t emg_acq_init(emg_acq_t *acq, const emg_acq_config_t *cfg) {
    if (!acq || !cfg) return HAL_ERR_INVALID_ARG;
    if (acq->initialized) return HAL_ERR_ALREADY_INIT;
    if (cfg->channel_count == 0) return HAL_ERR_INVALID_ARG;
    if (cfg->channel_count > EMG_ACQ_MAX_CHANNELS) return HAL_ERR_NOT_SUPPORTED;
    if (!cfg->buffer || cfg->buffer_capacity == 0) return HAL_ERR_INVALID_ARG;
    if (cfg->hal_config.sampling_rate_hz == 0) return HAL_ERR_INVALID_ARG;
    if (cfg->hal_config.sampling_rate_hz > HAL_EMG_MAX_SAMPLING_RATE_HZ) return HAL_ERR_OUT_OF_RANGE; /* D-D */
    if (cfg->hal_config.adc_resolution_bits < 1 || cfg->hal_config.adc_resolution_bits > 24) return HAL_ERR_INVALID_ARG;
    if (!isfinite(cfg->timing_tolerance) || cfg->timing_tolerance <= 0.0f || cfg->timing_tolerance >= 1.0f) {
        return HAL_ERR_INVALID_ARG;
    }
    if (cfg->resync_samples < EMG_ACQ_RESYNC_SAMPLES_MIN) return HAL_ERR_INVALID_ARG; /* uint8_t: <= 255 */

    hal_status_t res = hal_emg_init(&cfg->hal_config);
    if (res != HAL_OK) return res;

    memset(acq, 0, sizeof(*acq));
    acq->cfg = *cfg;
    acq->period_us = 1.0e6 / (double)cfg->hal_config.sampling_rate_hz;
    {
        uint8_t bits = cfg->hal_config.adc_resolution_bits;
        if (cfg->signed_counts) {
            acq->counts_min = -(int32_t)(1L << (bits - 1));
            acq->counts_max = (int32_t)((1L << (bits - 1)) - 1);
        } else {
            acq->counts_min = 0;
            acq->counts_max = (int32_t)((1L << bits) - 1);
        }
    }
    acq->initialized = true;
    return HAL_OK;
}

/* Apply the value and timing checks to one freshly read sample. */
static void emg_acq_validate(emg_acq_t *acq, emg_acq_record_t *rec) {
    emg_acq_stats_t *st = &acq->stats;
    rec->flags = 0;
    rec->missing_before = 0;

    if (rec->sample.status != EMG_STATUS_OK) { rec->flags |= EMG_ACQ_FLAG_STATUS_NOT_OK; st->status_not_ok++; }
    if (!isfinite(rec->sample.voltage_mv))   { rec->flags |= EMG_ACQ_FLAG_NON_FINITE;    st->non_finite++; }
    if (rec->sample.raw_counts < acq->counts_min || rec->sample.raw_counts > acq->counts_max) {
        rec->flags |= EMG_ACQ_FLAG_COUNTS_RANGE; st->counts_out_of_range++;
    }

    if (acq->have_last_timestamp) {
        hal_timestamp_us_t now = rec->sample.timestamp_us;
        hal_timestamp_us_t prev = acq->last_timestamp;
        if (now == prev) {
            rec->flags |= EMG_ACQ_FLAG_DUPLICATE_TS; st->duplicate_timestamps++;
            acq->cand_count = 0;  /* stream is still on the old timeline */
        } else if (now < prev) {
            rec->flags |= EMG_ACQ_FLAG_OUT_OF_ORDER_TS; st->out_of_order_timestamps++;
            /* Re-synchronisation candidate (audit D-B): count consecutive
             * backward samples that are spaced like a normal stream. */
            double tol = (double)acq->cfg.timing_tolerance;
            bool consistent = false;
            if (acq->cand_count > 0 && now > acq->cand_last_timestamp) {
                double dtc = (double)(now - acq->cand_last_timestamp);
                consistent = dtc >= (1.0 - tol) * acq->period_us && dtc <= (1.0 + tol) * acq->period_us;
            }
            acq->cand_count = consistent ? acq->cand_count + 1u : 1u;
            acq->cand_last_timestamp = now;
            if (acq->cand_count >= acq->cfg.resync_samples) {
                acq->last_timestamp = now;      /* re-anchor on the new timeline */
                acq->cand_count = 0;
                rec->flags |= EMG_ACQ_FLAG_RESYNC;
                st->timestamp_resyncs++;
            }
        } else {
            acq->cand_count = 0;  /* forward again: earlier backward samples were isolated */
            double dt = (double)(now - prev);
            double tol = (double)acq->cfg.timing_tolerance;
            if (dt > (1.0 + tol) * acq->period_us) {
                double periods = floor(dt / acq->period_us + 0.5);
                uint32_t missing = (periods >= 1.0) ? (uint32_t)(periods - 1.0) : 0u;
                if (missing == 0) missing = 1; /* beyond tolerance: at least one sample lost */
                rec->flags |= EMG_ACQ_FLAG_GAP_BEFORE;
                rec->missing_before = missing;
                st->gaps++;
                st->missing_estimated += missing;
            } else if (dt < (1.0 - tol) * acq->period_us) {
                rec->flags |= EMG_ACQ_FLAG_EARLY; st->early_samples++;
            }
            acq->last_timestamp = now;
        }
    } else {
        acq->last_timestamp = rec->sample.timestamp_us;
        acq->have_last_timestamp = true;
    }

    if ((rec->flags & EMG_ACQ_REJECT_MASK) == 0) st->samples_valid++;
}

hal_status_t emg_acq_poll(emg_acq_t *acq, uint32_t max_samples, uint32_t *out_read) {
    if (out_read) *out_read = 0;
    if (!acq || !out_read) return HAL_ERR_INVALID_ARG;
    if (!acq->initialized) return HAL_ERR_NOT_INITIALIZED;

    for (uint32_t i = 0; i < max_samples; i++) {
        emg_acq_record_t rec;
        hal_status_t res = hal_emg_read_sample(&rec.sample);
        if (res != HAL_OK) {
            acq->stats.hal_errors++;
            return res;
        }
        acq->stats.samples_read++;
        rec.index = acq->next_index++;
        emg_acq_validate(acq, &rec);

        acq->cfg.buffer[acq->head] = rec;
        acq->head = (acq->head + 1u) % acq->cfg.buffer_capacity;
        if (acq->count < acq->cfg.buffer_capacity) {
            acq->count++;
        } else {
            acq->stats.buffer_overruns++; /* oldest record was overwritten */
        }
        (*out_read)++;
    }
    return HAL_OK;
}

hal_status_t emg_acq_pop(emg_acq_t *acq, emg_acq_record_t *out_record) {
    if (!acq || !out_record) return HAL_ERR_INVALID_ARG;
    if (!acq->initialized) return HAL_ERR_NOT_INITIALIZED;
    if (acq->count == 0) return HAL_ERR_TIMEOUT;
    uint32_t tail = (acq->head + acq->cfg.buffer_capacity - acq->count) % acq->cfg.buffer_capacity;
    *out_record = acq->cfg.buffer[tail];
    acq->count--;
    return HAL_OK;
}

uint32_t emg_acq_available(const emg_acq_t *acq) {
    if (!acq || !acq->initialized) return 0;
    return acq->count;
}

hal_status_t emg_acq_get_stats(const emg_acq_t *acq, emg_acq_stats_t *out_stats) {
    if (!acq || !out_stats) return HAL_ERR_INVALID_ARG;
    if (!acq->initialized) return HAL_ERR_NOT_INITIALIZED;
    *out_stats = acq->stats;
    return HAL_OK;
}

bool emg_acq_record_is_usable(const emg_acq_record_t *record) {
    return record != NULL && (record->flags & EMG_ACQ_REJECT_MASK) == 0;
}

hal_status_t emg_acq_deinit(emg_acq_t *acq) {
    if (!acq) return HAL_ERR_INVALID_ARG;
    if (!acq->initialized) return HAL_ERR_NOT_INITIALIZED;
    hal_status_t res = hal_emg_deinit();
    memset(acq, 0, sizeof(*acq)); /* also drops the buffer pointer */
    return res;
}
