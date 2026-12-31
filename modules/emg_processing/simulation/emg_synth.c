/**
 * @file    emg_synth.c
 * @brief   Deterministic SYNTHETIC EMG generator (arbitrary units). See emg_synth.h.
 */
#include "emg_synth.h"
#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static uint32_t xorshift32(uint32_t *state) {
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

/* Uniform in (0, 1]: top 24 bits + 1, so log() never sees 0. */
static double uniform01(uint32_t *state) {
    return ((double)(xorshift32(state) >> 8) + 1.0) / 16777216.0;
}

/* One standard normal sample (Box-Muller, cosine branch). */
static double gaussian(uint32_t *state) {
    double u1 = uniform01(state);
    double u2 = uniform01(state);
    return sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);
}

bool emg_synth_init(emg_synth_t *s, const emg_synth_config_t *cfg) {
    if (!s || !cfg || cfg->fs_hz <= 0.0 || cfg->seed == 0) return false;
    if (cfg->clip_enabled && !(cfg->clip_low < cfg->clip_high)) return false;
    memset(s, 0, sizeof(*s));
    s->cfg = *cfg;
    s->rng = cfg->seed;
    return true;
}

float emg_synth_burst_envelope(const emg_synth_config_t *cfg, double t, float *out_amp) {
    /* Overlapping bursts: the one with the largest e * amplitude wins. */
    float best = 0.0f, amp = 0.0f, best_level = 0.0f;
    for (uint32_t i = 0; i < cfg->burst_count; i++) {
        const emg_synth_burst_t *b = &cfg->bursts[i];
        double rel = t - b->start_s;
        if (rel < 0.0 || rel > b->duration_s) continue;
        double r = cfg->ramp_s, e = 1.0;
        if (r > 0.0) {
            if (rel < r) e = 0.5 - 0.5 * cos(M_PI * rel / r);
            else if (rel > b->duration_s - r) e = 0.5 - 0.5 * cos(M_PI * (b->duration_s - rel) / r);
        }
        float level = (float)e * b->amplitude;
        if (level > best_level) { best_level = level; best = (float)e; amp = b->amplitude; }
    }
    if (out_amp) *out_amp = amp;
    return best;
}

void emg_synth_next(emg_synth_t *s, emg_synth_sample_t *out) {
    const emg_synth_config_t *c = &s->cfg;
    double t = (double)s->n / c->fs_hz;

    /* Random draws happen for every sample (also missing ones), so a gap
     * does not shift the noise sequence of the samples after it. */
    double rest  = gaussian(&s->rng);
    double burst = gaussian(&s->rng);
    double white = gaussian(&s->rng);

    float amp = 0.0f;
    float env = emg_synth_burst_envelope(c, t, &amp);

    double v = c->dc_offset
             + c->rest_noise_std * rest
             + (double)env * amp * burst
             + (c->mains_hz > 0.0 ? c->mains_amp * sin(2.0 * M_PI * c->mains_hz * t) : 0.0)
             + (c->motion_hz > 0.0 ? c->motion_amp * sin(2.0 * M_PI * c->motion_hz * t) : 0.0)
             + c->hf_noise_std * (white - s->prev_white) / sqrt(2.0); /* unit-variance difference */
    s->prev_white = (float)white;

    out->clipped = false;
    if (c->clip_enabled) {
        if (v < c->clip_low)  { v = c->clip_low;  out->clipped = true; }
        if (v > c->clip_high) { v = c->clip_high; out->clipped = true; }
    }
    double counts = floor((double)c->counts_offset + v * (double)c->counts_per_unit + 0.5);
    if (counts < 0.0) counts = 0.0;
    if (counts > (double)c->counts_max) counts = (double)c->counts_max;

    out->value = (float)v;
    out->counts = (int32_t)counts;
    out->t_s = t;
    out->missing = false;
    for (uint32_t i = 0; i < c->gap_count; i++) {
        if (s->n >= c->gaps[i].start_index && s->n < c->gaps[i].start_index + c->gaps[i].length) out->missing = true;
    }
    s->n++;
}
