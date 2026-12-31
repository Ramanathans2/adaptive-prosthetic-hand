/** @file emg_activation.c - see emg_activation.h */
#include "emg/emg_activation.h"
#include <math.h>
#include <string.h>

hal_status_t emg_activation_default_config(emg_activation_config_t *cfg) {
    if (!cfg) return HAL_ERR_INVALID_ARG;
    cfg->settle_ticks = 50;
    cfg->calibration_ticks = 200;
    cfg->on_sigma = 6.0f;
    cfg->min_delta = 20.0f;
    cfg->off_ratio = 0.5f;
    cfg->max_rest_deviation = 25.0f;
    cfg->debounce_ticks = 8;
    cfg->max_invalid_ticks = 50;
    return HAL_OK;
}

hal_status_t emg_activation_init(emg_activation_t *a, const emg_activation_config_t *cfg) {
    if (!a || !cfg || cfg->calibration_ticks < 2 || cfg->debounce_ticks == 0 || cfg->max_invalid_ticks == 0 ||
        !isfinite(cfg->on_sigma) || !isfinite(cfg->min_delta) || !isfinite(cfg->max_rest_deviation) ||
        cfg->on_sigma <= 0.0f || cfg->min_delta <= 0.0f || cfg->max_rest_deviation <= 0.0f ||
        !(cfg->off_ratio > 0.0f && cfg->off_ratio < 1.0f)) return HAL_ERR_INVALID_ARG;
    memset(a, 0, sizeof *a);
    a->cfg = *cfg;
    a->initialized = true;
    return HAL_OK;
}

static void calibrate(emg_activation_t *a, float x) {
    a->ticks++;
    if (a->ticks <= a->cfg.settle_ticks) return;
    a->sum += x;
    a->sum_sq += x * x;
    if (a->ticks < a->cfg.settle_ticks + a->cfg.calibration_ticks) return;
    float n = (float)a->cfg.calibration_ticks, mean = a->sum / n, var = a->sum_sq / n - mean * mean;
    float dev = var > 0.0f ? sqrtf(var) : 0.0f;
    a->ticks = a->cfg.settle_ticks;
    a->sum = a->sum_sq = 0.0f;
    if (dev > a->cfg.max_rest_deviation) { a->out.calibration_retries++; return; } /* the user moved */
    float rise = a->cfg.on_sigma * dev;
    if (rise < a->cfg.min_delta) rise = a->cfg.min_delta;
    a->out.rest_level = mean;
    a->out.on_level = mean + rise;
    a->out.off_level = mean + a->cfg.off_ratio * rise;
    a->out.calibrated = true;
}

hal_status_t emg_activation_update(emg_activation_t *a, float envelope, bool valid, emg_activation_output_t *out) {
    if (!a || !out) return HAL_ERR_INVALID_ARG;
    if (!a->initialized) return HAL_ERR_NOT_INITIALIZED;
    a->out.onset = false;
    if (!valid || !isfinite(envelope)) {
        if (a->invalid_ticks < a->cfg.max_invalid_ticks) a->invalid_ticks++;
        if (a->invalid_ticks >= a->cfg.max_invalid_ticks) { /* never act on a lost signal */
            a->out.signal_lost = true;
            a->out.active = false;
            a->change_ticks = 0;
        }
    } else {
        a->invalid_ticks = 0;
        a->out.signal_lost = false;
        if (!a->out.calibrated) {
            calibrate(a, envelope);
        } else {
            bool wants_change = a->out.active ? envelope < a->out.off_level : envelope > a->out.on_level;
            a->change_ticks = wants_change ? a->change_ticks + 1u : 0u;
            if (a->change_ticks >= a->cfg.debounce_ticks) {
                a->change_ticks = 0;
                a->out.active = !a->out.active;
                a->out.onset = a->out.active;
            }
        }
    }
    *out = a->out;
    return HAL_OK;
}
