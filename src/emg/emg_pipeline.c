/**
 * @file    emg_pipeline.c
 * @module  EMG Processing (MOD-03): processing pipeline
 * @brief   See include/emg/emg_pipeline.h.
 *
 * Missing / invalid samples: the sample is NOT fed to any filter (feeding a
 * substitute value would inject an artificial step). Filter state therefore
 * assumes the stream is continuous; after a long gap the caller should call
 * emg_pipeline_reset_channel().
 */
#include "emg/emg_pipeline.h"
#include "hal/hal_emg.h"   /* HAL_EMG_MAX_SAMPLING_RATE_HZ */
#include <math.h>
#include <string.h>

/* Design one filter; record warnings; refuse near-Nyquist unless accepted. */
static hal_status_t design(emg_pipeline_t *p, emg_biquad_type_t type, double f0, double q,
                           emg_biquad_coeffs_t *out) {
    uint8_t warn = 0;
    hal_status_t r = emg_biquad_design(type, p->cfg.fs_hz, f0, q, out, &warn);
    if (r != HAL_OK) return r;
    p->design_warnings |= warn;
    if ((warn & EMG_BIQUAD_WARN_NEAR_NYQUIST) && !p->cfg.accept_near_nyquist) return HAL_ERR_OUT_OF_RANGE;
    return HAL_OK;
}

hal_status_t emg_pipeline_init(emg_pipeline_t *p, const emg_pipeline_config_t *cfg) {
    if (!p || !cfg) return HAL_ERR_INVALID_ARG;
    memset(p, 0, sizeof(*p));
    if (cfg->channel_count == 0) return HAL_ERR_INVALID_ARG;
    if (cfg->channel_count > EMG_PIPELINE_MAX_CHANNELS) return HAL_ERR_NOT_SUPPORTED;
    if (!isfinite(cfg->fs_hz) || cfg->fs_hz <= 0.0) return HAL_ERR_OUT_OF_RANGE;
    if (cfg->fs_hz > (double)HAL_EMG_MAX_SAMPLING_RATE_HZ) return HAL_ERR_OUT_OF_RANGE; /* D-D */
    p->cfg = *cfg;

    if (cfg->mode == EMG_PROCESS_PRECONDITIONED) {
        /* Reject any RAW-only setting rather than silently applying it. */
        if (cfg->highpass_hz != 0.0 || cfg->lowpass_hz != 0.0 || cfg->notch_enabled ||
            cfg->notch_hz != 0.0 || cfg->window_len != 0 || cfg->window_storage != NULL) {
            return HAL_ERR_INVALID_ARG;
        }
        p->initialized = true;
        return HAL_OK;
    }
    if (cfg->mode != EMG_PROCESS_RAW) return HAL_ERR_INVALID_ARG;
    if (cfg->envelope_method != EMG_ENVELOPE_MAV && cfg->envelope_method != EMG_ENVELOPE_RMS) return HAL_ERR_INVALID_ARG;
    if (cfg->window_len == 0 || cfg->window_len > EMG_WINDOW_MAX_LEN || cfg->resync_interval == 0) return HAL_ERR_INVALID_ARG;
    if (!cfg->window_storage || cfg->window_storage_len < (uint32_t)cfg->channel_count * cfg->window_len) {
        return HAL_ERR_INVALID_ARG;
    }
    if (!(cfg->highpass_hz < cfg->lowpass_hz)) return HAL_ERR_INVALID_ARG; /* empty pass band */

    emg_biquad_coeffs_t hp, nt, lp;
    hal_status_t r = design(p, EMG_BIQUAD_HIGHPASS, cfg->highpass_hz, cfg->highpass_q, &hp);
    if (r == HAL_OK) r = design(p, EMG_BIQUAD_LOWPASS, cfg->lowpass_hz, cfg->lowpass_q, &lp);
    if (r == HAL_OK && cfg->notch_enabled) r = design(p, EMG_BIQUAD_NOTCH, cfg->notch_hz, cfg->notch_q, &nt);
    if (r != HAL_OK) { p->initialized = false; return r; }

    for (uint8_t c = 0; c < cfg->channel_count; c++) {
        emg_pipeline_channel_t *ch = &p->ch[c];
        emg_biquad_init(&ch->hp, &hp);
        emg_biquad_init(&ch->lp, &lp);
        if (cfg->notch_enabled) emg_biquad_init(&ch->notch, &nt);
        r = emg_window_init(&ch->window, cfg->window_storage + (size_t)c * cfg->window_len,
                            cfg->window_len, cfg->resync_interval);
        if (r != HAL_OK) return r;
    }
    p->initialized = true;
    return HAL_OK;
}

hal_status_t emg_pipeline_process(emg_pipeline_t *p, uint8_t ch, float x, bool usable,
                                  emg_pipeline_output_t *out) {
    if (!p || !out) return HAL_ERR_INVALID_ARG;
    if (!p->initialized) return HAL_ERR_NOT_INITIALIZED;
    if (ch >= p->cfg.channel_count) return HAL_ERR_INVALID_ARG;
    emg_pipeline_channel_t *c = &p->ch[ch];

    if (!usable || !isfinite(x)) {
        c->skipped++;
        *out = c->last;
        out->valid = false;
        return HAL_OK;
    }

    emg_pipeline_output_t o;
    memset(&o, 0, sizeof(o));
    o.input = x;
    o.valid = true;

    if (p->cfg.mode == EMG_PROCESS_PRECONDITIONED) {
        o.filtered = x;
        o.rectified = x;
        o.envelope = x;
    } else {
        if (!c->primed && p->cfg.prime_on_first_sample) {
            emg_biquad_prime(&c->hp, x); /* HP output starts at 0; later stages already at rest */
        }
        c->primed = true;
        /* Numeric-fault guard (audit D-A): a finite but extreme input can
         * overflow float arithmetic. Every stage output AND the filter states
         * are checked before anything reaches the envelope window. */
        bool ok = true;
        float y = emg_biquad_process(&c->hp, x);
        ok = ok && isfinite(y) && isfinite(c->hp.z1) && isfinite(c->hp.z2);
        if (ok && p->cfg.notch_enabled) {
            y = emg_biquad_process(&c->notch, y);
            ok = isfinite(y) && isfinite(c->notch.z1) && isfinite(c->notch.z2);
        }
        if (ok) {
            y = emg_biquad_process(&c->lp, y);
            ok = isfinite(y) && isfinite(c->lp.z1) && isfinite(c->lp.z2);
        }
        if (ok) ok = (emg_window_push(&c->window, y) == HAL_OK);
        if (ok) {
            o.mav = emg_window_mav(&c->window);
            o.rms = emg_window_rms(&c->window);
            ok = isfinite(o.mav) && isfinite(o.rms);
        }
        if (!ok) {
            /* Recovery: discard this channel's filter and window state; the
             * next usable sample is treated as the channel's first sample
             * (re-primed if prime_on_first_sample). No stale value is ever
             * reported as valid. Other channels are untouched. */
            c->numeric_faults++;
            emg_pipeline_reset_channel(p, ch);
            memset(out, 0, sizeof(*out));
            out->input = x;
            out->valid = false;
            out->numeric_fault = true;
            return HAL_OK;
        }
        o.filtered = y;
        o.rectified = emg_rectify(y);
        o.envelope = (p->cfg.envelope_method == EMG_ENVELOPE_MAV) ? o.mav : o.rms;
        o.window_full = emg_window_is_full(&c->window);
    }
    c->processed++;
    c->last = o;
    *out = o;
    return HAL_OK;
}

hal_status_t emg_pipeline_reset_channel(emg_pipeline_t *p, uint8_t ch) {
    if (!p) return HAL_ERR_INVALID_ARG;
    if (!p->initialized) return HAL_ERR_NOT_INITIALIZED;
    if (ch >= p->cfg.channel_count) return HAL_ERR_INVALID_ARG;
    emg_pipeline_channel_t *c = &p->ch[ch];
    if (p->cfg.mode == EMG_PROCESS_RAW) {
        emg_biquad_reset(&c->hp);
        emg_biquad_reset(&c->notch);
        emg_biquad_reset(&c->lp);
        emg_window_reset(&c->window);
    }
    c->primed = false;
    memset(&c->last, 0, sizeof(c->last));
    return HAL_OK;
}

void emg_pipeline_deinit(emg_pipeline_t *p) {
    if (!p) return;
    p->initialized = false;
}
