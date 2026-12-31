/**
 * @file    emg_biquad.c
 * @module  EMG Processing (MOD-03): second-order IIR filters
 * @brief   RBJ "Audio EQ Cookbook" biquad design + DF2T processing.
 *
 *   w0 = 2*pi*f0/fs,  alpha = sin(w0) / (2*Q),  c = cos(w0)
 *
 *               b0          b1          b2        a0          a1       a2
 *   LOWPASS   (1-c)/2      1-c        (1-c)/2   1+alpha     -2c     1-alpha
 *   HIGHPASS  (1+c)/2   -(1+c)        (1+c)/2   1+alpha     -2c     1-alpha
 *   NOTCH       1         -2c           1       1+alpha     -2c     1-alpha
 *
 * All coefficients are divided by a0. Reference: R. Bristow-Johnson,
 * "Cookbook formulae for audio EQ biquad filter coefficients".
 * Docs: modules/emg_processing/SIGNAL_PROCESSING.md
 */
#include "emg/emg_biquad.h"
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

bool emg_biquad_coeffs_are_stable(const emg_biquad_coeffs_t *c) {
    if (!c) return false;
    if (!isfinite(c->b0) || !isfinite(c->b1) || !isfinite(c->b2) ||
        !isfinite(c->a1) || !isfinite(c->a2)) return false;
    /* Stability triangle for 1 + a1 z^-1 + a2 z^-2 (Jury criterion). */
    return fabsf(c->a2) < 1.0f && fabsf(c->a1) < 1.0f + c->a2;
}

hal_status_t emg_biquad_design(emg_biquad_type_t type, double fs_hz, double f0_hz, double q,
                               emg_biquad_coeffs_t *out, uint8_t *out_warn) {
    return emg_biquad_design_ex(type, fs_hz, f0_hz, q, EMG_BIQUAD_LOW_FREQ_FRACTION_DEFAULT, out, out_warn);
}

hal_status_t emg_biquad_design_ex(emg_biquad_type_t type, double fs_hz, double f0_hz, double q,
                                  double low_freq_fraction, emg_biquad_coeffs_t *out, uint8_t *out_warn) {
    if (out_warn) *out_warn = EMG_BIQUAD_WARN_NONE;
    if (!out) return HAL_ERR_INVALID_ARG;
    if (!isfinite(low_freq_fraction) || low_freq_fraction < 0.0 || low_freq_fraction >= 0.5) return HAL_ERR_INVALID_ARG;
    if (type != EMG_BIQUAD_LOWPASS && type != EMG_BIQUAD_HIGHPASS && type != EMG_BIQUAD_NOTCH) {
        return HAL_ERR_INVALID_ARG;
    }
    if (!isfinite(fs_hz) || !isfinite(f0_hz) || !isfinite(q)) return HAL_ERR_INVALID_ARG;
    if (fs_hz <= 0.0 || f0_hz <= 0.0 || f0_hz >= fs_hz / 2.0) return HAL_ERR_OUT_OF_RANGE;
    if (q < EMG_BIQUAD_Q_MIN || q > EMG_BIQUAD_Q_MAX) return HAL_ERR_OUT_OF_RANGE;

    double w0 = 2.0 * M_PI * f0_hz / fs_hz;
    double c = cos(w0);
    double alpha = sin(w0) / (2.0 * q);
    double a0 = 1.0 + alpha;
    double b0, b1, b2;

    switch (type) {
        case EMG_BIQUAD_LOWPASS:  b0 = (1.0 - c) / 2.0; b1 = 1.0 - c;    b2 = b0;  break;
        case EMG_BIQUAD_HIGHPASS: b0 = (1.0 + c) / 2.0; b1 = -(1.0 + c); b2 = b0;  break;
        default:                  b0 = 1.0;             b1 = -2.0 * c;   b2 = 1.0; break; /* NOTCH */
    }

    emg_biquad_coeffs_t r;
    r.b0 = (float)(b0 / a0);
    r.b1 = (float)(b1 / a0);
    r.b2 = (float)(b2 / a0);
    r.a1 = (float)(-2.0 * c / a0);
    r.a2 = (float)((1.0 - alpha) / a0);
    if (!emg_biquad_coeffs_are_stable(&r)) return HAL_ERR_OUT_OF_RANGE;

    if (out_warn && f0_hz >= EMG_BIQUAD_NEAR_NYQUIST_FRACTION * fs_hz) *out_warn |= EMG_BIQUAD_WARN_NEAR_NYQUIST;
    if (out_warn && f0_hz < low_freq_fraction * fs_hz) *out_warn |= EMG_BIQUAD_WARN_LOW_FREQUENCY;
    *out = r;
    return HAL_OK;
}

hal_status_t emg_biquad_init(emg_biquad_t *f, const emg_biquad_coeffs_t *c) {
    if (!f || !c) return HAL_ERR_INVALID_ARG;
    if (!emg_biquad_coeffs_are_stable(c)) return HAL_ERR_OUT_OF_RANGE;
    f->c = *c;
    f->z1 = 0.0f;
    f->z2 = 0.0f;
    f->initialized = true;
    return HAL_OK;
}

float emg_biquad_process(emg_biquad_t *f, float x) {
    if (!f || !f->initialized) return 0.0f;
    float y = f->c.b0 * x + f->z1;
    f->z1 = f->c.b1 * x - f->c.a1 * y + f->z2;
    f->z2 = f->c.b2 * x - f->c.a2 * y;
    return y;
}

void emg_biquad_reset(emg_biquad_t *f) {
    if (!f) return;
    f->z1 = 0.0f;
    f->z2 = 0.0f;
}

void emg_biquad_prime(emg_biquad_t *f, float x0) {
    if (!f || !f->initialized) return;
    /* DC gain H(1) = (b0+b1+b2)/(1+a1+a2); denominator > 0 for a stable filter. */
    double dc = ((double)f->c.b0 + f->c.b1 + f->c.b2) / (1.0 + f->c.a1 + f->c.a2);
    double y = dc * x0;
    double z2 = (double)f->c.b2 * x0 - (double)f->c.a2 * y;
    double z1 = (double)f->c.b1 * x0 - (double)f->c.a1 * y + z2;
    f->z1 = (float)z1;
    f->z2 = (float)z2;
}

double emg_biquad_magnitude(const emg_biquad_coeffs_t *c, double fs_hz, double f_hz) {
    if (!c || fs_hz <= 0.0) return 0.0;
    double w = 2.0 * M_PI * f_hz / fs_hz;
    /* Evaluate numerator and denominator at z = e^{jw}: sum_k coef_k * e^{-jkw}. */
    double nr = c->b0 + c->b1 * cos(w) + c->b2 * cos(2.0 * w);
    double ni = -(c->b1 * sin(w) + c->b2 * sin(2.0 * w));
    double dr = 1.0 + c->a1 * cos(w) + c->a2 * cos(2.0 * w);
    double di = -(c->a1 * sin(w) + c->a2 * sin(2.0 * w));
    return sqrt((nr * nr + ni * ni) / (dr * dr + di * di));
}
