/**
 * @file    emg_biquad.h
 * @module  EMG Processing (MOD-03): second-order IIR filters
 * @brief   RBJ-cookbook biquad design (high-pass, low-pass, notch) and a
 *          Direct Form II Transposed (DF2T) float implementation.
 *
 * Transfer function (normalised, a0 = 1):
 *            b0 + b1 z^-1 + b2 z^-2
 *   H(z) = ---------------------------
 *            1  + a1 z^-1 + a2 z^-2
 *
 * DF2T difference equations (state z1, z2):
 *   y  = b0*x + z1
 *   z1 = b1*x - a1*y + z2
 *   z2 = b2*x - a2*y
 *
 * Coefficients are computed in double and stored as float. Portable C99,
 * no dynamic memory, no hardware dependency. Full derivation and limits:
 * modules/emg_processing/SIGNAL_PROCESSING.md
 */
#ifndef EMG_BIQUAD_H
#define EMG_BIQUAD_H

#ifdef __cplusplus
extern "C" {
#endif

#include "hal/hal_common.h"

typedef enum {
    EMG_BIQUAD_LOWPASS  = 0,
    EMG_BIQUAD_HIGHPASS = 1,
    EMG_BIQUAD_NOTCH    = 2
} emg_biquad_type_t;

/** Frequencies at or above this fraction of fs produce EMG_BIQUAD_WARN_NEAR_NYQUIST. */
#define EMG_BIQUAD_NEAR_NYQUIST_FRACTION 0.4
/** Quality factor accepted range. */
#define EMG_BIQUAD_Q_MIN 0.1
#define EMG_BIQUAD_Q_MAX 100.0

/** Default low-frequency warning threshold: f0 < 0.001 * fs (audit D-E). */
#define EMG_BIQUAD_LOW_FREQ_FRACTION_DEFAULT 0.001

/** Design warnings (bitmask). A warning does not stop the design itself and
 *  never changes the coefficients; it tells the caller the design is
 *  numerically questionable in single precision. */
#define EMG_BIQUAD_WARN_NONE          0x00u
#define EMG_BIQUAD_WARN_NEAR_NYQUIST  0x01u /**< f0 >= 0.4 * fs: response strongly warped near Nyquist        */
#define EMG_BIQUAD_WARN_LOW_FREQUENCY 0x02u /**< f0 < low_fraction * fs: poles crowd z = 1, float coefficient
                                                 rounding distorts the response (see SIGNAL_PROCESSING.md 2.6) */

typedef struct {
    float b0, b1, b2; /**< feed-forward coefficients              */
    float a1, a2;     /**< feedback coefficients (a0 normalised)  */
} emg_biquad_coeffs_t;

typedef struct {
    emg_biquad_coeffs_t c;
    float z1, z2;     /**< DF2T state, retained between samples    */
    bool  initialized;
} emg_biquad_t;

/**
 * Design RBJ cookbook coefficients.
 * @param fs_hz    sampling frequency, finite and > 0
 * @param f0_hz    cutoff (LP/HP) or centre (notch), finite, 0 < f0 < fs/2
 * @param q        quality factor, finite, EMG_BIQUAD_Q_MIN..EMG_BIQUAD_Q_MAX
 * @param out_warn optional; receives EMG_BIQUAD_WARN_* flags
 * @return HAL_OK; HAL_ERR_INVALID_ARG (NULL out, unknown type, non-finite input);
 *         HAL_ERR_OUT_OF_RANGE (fs <= 0, f0 <= 0, f0 >= fs/2, q out of range,
 *         or resulting coefficients non-finite / unstable)
 */
hal_status_t emg_biquad_design(emg_biquad_type_t type, double fs_hz, double f0_hz, double q,
                               emg_biquad_coeffs_t *out, uint8_t *out_warn);

/**
 * As emg_biquad_design(), with a configurable low-frequency warning threshold:
 * EMG_BIQUAD_WARN_LOW_FREQUENCY is set when f0 < low_freq_fraction * fs.
 * low_freq_fraction must be finite and in [0, 0.5); 0 disables the warning.
 * emg_biquad_design() uses EMG_BIQUAD_LOW_FREQ_FRACTION_DEFAULT.
 * @return as emg_biquad_design(); HAL_ERR_INVALID_ARG for a bad fraction.
 */
hal_status_t emg_biquad_design_ex(emg_biquad_type_t type, double fs_hz, double f0_hz, double q,
                                  double low_freq_fraction, emg_biquad_coeffs_t *out, uint8_t *out_warn);

/** True when all coefficients are finite and both poles lie strictly inside the unit circle
 *  (|a2| < 1 and |a1| < 1 + a2). */
bool emg_biquad_coeffs_are_stable(const emg_biquad_coeffs_t *c);

/** Load coefficients and zero the state. HAL_ERR_OUT_OF_RANGE if not stable. */
hal_status_t emg_biquad_init(emg_biquad_t *f, const emg_biquad_coeffs_t *c);

/** Process one sample (returns 0 if f is NULL or not initialised). */
float emg_biquad_process(emg_biquad_t *f, float x);

/** Zero the state (the next output is as if the filter had seen only zeros). */
void emg_biquad_reset(emg_biquad_t *f);

/**
 * Set the state to the steady state for a constant input x0, so that a
 * constant x0 produces the constant output H(1)*x0 from the very first sample.
 * Used to avoid the start-up transient caused by a DC offset.
 */
void emg_biquad_prime(emg_biquad_t *f, float x0);

/** Magnitude |H(e^{j*2*pi*f/fs})| computed analytically from the coefficients. */
double emg_biquad_magnitude(const emg_biquad_coeffs_t *c, double fs_hz, double f_hz);

#ifdef __cplusplus
}
#endif

#endif /* EMG_BIQUAD_H */
