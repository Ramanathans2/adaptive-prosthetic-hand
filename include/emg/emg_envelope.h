/**
 * @file    emg_envelope.h
 * @module  EMG Processing (MOD-03): rectification and amplitude envelope
 * @brief   Full-wave rectification and a moving window that provides both
 *          the Mean Absolute Value (MAV) and the Root Mean Square (RMS):
 *
 *            MAV = (1/N) * sum |x_i|          RMS = sqrt( (1/N) * sum x_i^2 )
 *
 *          over the last N samples (N = window length). Until N samples
 *          have been pushed, the window averages over the samples it has
 *          (count < N) and reports itself as not yet full.
 *
 * Running sums are kept in double and recomputed from the stored samples
 * every `resync_interval` pushes to bound accumulated rounding error.
 * The sample storage is caller-owned; no dynamic memory.
 * Docs: modules/emg_processing/SIGNAL_PROCESSING.md
 */
#ifndef EMG_ENVELOPE_H
#define EMG_ENVELOPE_H

#ifdef __cplusplus
extern "C" {
#endif

#include "hal/hal_common.h"

#define EMG_WINDOW_MAX_LEN 65535u

/** Full-wave rectification: |x|. NaN stays NaN (callers must reject NaN first). */
float emg_rectify(float x);

typedef struct {
    float   *buf;              /**< caller-owned storage, `len` floats         */
    uint32_t len;              /**< window length N                             */
    uint32_t pos;              /**< next write position                         */
    uint32_t count;            /**< samples currently in the window (<= len)    */
    uint32_t resync_interval;  /**< pushes between exact recomputations         */
    uint32_t since_resync;
    double   sum_abs;          /**< running sum of |x|                          */
    double   sum_sq;           /**< running sum of x^2                          */
    bool     initialized;
} emg_window_t;

/**
 * @param buf              caller storage of `len` floats
 * @param len              1 .. EMG_WINDOW_MAX_LEN
 * @param resync_interval  >= 1 (e.g. len, or 4096)
 * @return HAL_OK, HAL_ERR_INVALID_ARG
 */
hal_status_t emg_window_init(emg_window_t *w, float *buf, uint32_t len, uint32_t resync_interval);

/** Add one sample (oldest drops out once full). HAL_ERR_INVALID_ARG for NaN/Inf (state unchanged). */
hal_status_t emg_window_push(emg_window_t *w, float x);

/** MAV over the samples currently held (0 when empty). */
float emg_window_mav(const emg_window_t *w);

/** RMS over the samples currently held (0 when empty). */
float emg_window_rms(const emg_window_t *w);

/** True once `len` samples have been pushed since init/reset. */
bool emg_window_is_full(const emg_window_t *w);

/** Empty the window (storage zeroed). */
void emg_window_reset(emg_window_t *w);

/** Recompute both sums exactly from the stored samples (also done automatically). */
void emg_window_resync(emg_window_t *w);

#ifdef __cplusplus
}
#endif

#endif /* EMG_ENVELOPE_H */
