/**
 * @file    emg_envelope.c
 * @module  EMG Processing (MOD-03): rectification and amplitude envelope
 * @brief   O(1)-per-sample moving MAV/RMS with periodic exact resync.
 *          See include/emg/emg_envelope.h.
 */
#include "emg/emg_envelope.h"
#include <math.h>
#include <string.h>

float emg_rectify(float x) {
    return fabsf(x);
}

hal_status_t emg_window_init(emg_window_t *w, float *buf, uint32_t len, uint32_t resync_interval) {
    if (!w || !buf || len == 0 || len > EMG_WINDOW_MAX_LEN || resync_interval == 0) return HAL_ERR_INVALID_ARG;
    w->buf = buf;
    w->len = len;
    w->resync_interval = resync_interval;
    w->initialized = true;
    emg_window_reset(w);
    return HAL_OK;
}

void emg_window_reset(emg_window_t *w) {
    if (!w || !w->initialized) return;
    memset(w->buf, 0, (size_t)w->len * sizeof(float));
    w->pos = 0;
    w->count = 0;
    w->since_resync = 0;
    w->sum_abs = 0.0;
    w->sum_sq = 0.0;
}

void emg_window_resync(emg_window_t *w) {
    if (!w || !w->initialized) return;
    double sa = 0.0, sq = 0.0;
    /* Slots not yet written are zero, so summing all len slots is exact. */
    for (uint32_t i = 0; i < w->len; i++) {
        double v = (double)w->buf[i];
        sa += fabs(v);
        sq += v * v;
    }
    w->sum_abs = sa;
    w->sum_sq = sq;
    w->since_resync = 0;
}

hal_status_t emg_window_push(emg_window_t *w, float x) {
    if (!w || !w->initialized) return HAL_ERR_INVALID_ARG;
    if (!isfinite(x)) return HAL_ERR_INVALID_ARG;
    double old = (double)w->buf[w->pos];  /* 0 while the window is filling */
    double v = (double)x;
    w->sum_abs += fabs(v) - fabs(old);
    w->sum_sq  += v * v - old * old;
    w->buf[w->pos] = x;
    w->pos = (w->pos + 1u) % w->len;
    if (w->count < w->len) w->count++;
    if (++w->since_resync >= w->resync_interval) emg_window_resync(w);
    return HAL_OK;
}

float emg_window_mav(const emg_window_t *w) {
    if (!w || !w->initialized || w->count == 0) return 0.0f;
    double m = w->sum_abs / (double)w->count;
    return (float)(m < 0.0 ? 0.0 : m); /* rounding can leave a tiny negative residue */
}

float emg_window_rms(const emg_window_t *w) {
    if (!w || !w->initialized || w->count == 0) return 0.0f;
    double ms = w->sum_sq / (double)w->count;
    return (float)sqrt(ms < 0.0 ? 0.0 : ms);
}

bool emg_window_is_full(const emg_window_t *w) {
    return w && w->initialized && w->count == w->len;
}
