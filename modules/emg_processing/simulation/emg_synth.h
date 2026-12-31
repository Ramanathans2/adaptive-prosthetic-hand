/**
 * @file    emg_synth.h
 * @module  EMG Processing (MOD-03): deterministic SYNTHETIC EMG generator
 * @brief   Reproducible test signal: DC offset + resting noise + activation
 *          bursts (Gaussian noise x raised-cosine envelope) + mains
 *          interference + low-frequency motion artefact + high-frequency
 *          noise, with optional clipping and missing samples.
 *
 * ALL AMPLITUDES ARE ARBITRARY SYNTHETIC UNITS (a.u.). They are NOT
 * microvolts or millivolts and NOT human measurements. `counts` comes from a
 * synthetic quantiser defined in the config; it is NOT an ADC conversion
 * model of the real hardware.
 *
 * Determinism: xorshift32 PRNG with a fixed seed + Box-Muller. Identical
 * config -> identical sequence on the same platform/libm.
 *
 * This is test/demo infrastructure (modules/), not production code (src/).
 */
#ifndef EMG_SYNTH_H
#define EMG_SYNTH_H

#include <stdint.h>
#include <stdbool.h>

typedef struct {
    double start_s;     /**< burst start time                     */
    double duration_s;  /**< burst length including ramps          */
    float  amplitude;   /**< noise standard deviation inside burst (a.u.) */
} emg_synth_burst_t;

typedef struct {
    uint32_t start_index; /**< first missing sample index */
    uint32_t length;      /**< number of missing samples  */
} emg_synth_gap_t;

typedef struct {
    double   fs_hz;
    uint32_t seed;              /**< non-zero                                   */
    float    dc_offset;         /**< a.u.                                       */
    float    rest_noise_std;    /**< resting Gaussian noise (a.u.)              */
    const emg_synth_burst_t *bursts; uint32_t burst_count;
    double   ramp_s;            /**< raised-cosine on/off ramp per burst        */
    double   mains_hz;          /**< 0 = none, 50 or 60                         */
    float    mains_amp;         /**< sine amplitude (a.u.)                      */
    double   motion_hz;         /**< low-frequency artefact (e.g. 1 Hz), 0 = none */
    float    motion_amp;
    float    hf_noise_std;      /**< first-difference of white noise (rises with frequency) */
    bool     clip_enabled;
    float    clip_low, clip_high; /**< a.u. saturation limits (synthetic)      */
    float    counts_offset;     /**< synthetic quantiser: counts = offset + value*per_unit */
    float    counts_per_unit;
    int32_t  counts_max;        /**< counts clamped to 0..counts_max             */
    const emg_synth_gap_t *gaps; uint32_t gap_count;
} emg_synth_config_t;

typedef struct {
    float   value;    /**< a.u., after clipping                     */
    int32_t counts;   /**< synthetic quantiser output               */
    bool    clipped;  /**< value hit a clip limit                   */
    bool    missing;  /**< this index is inside a configured gap    */
    double  t_s;      /**< n / fs                                   */
} emg_synth_sample_t;

typedef struct {
    emg_synth_config_t cfg;
    uint32_t n;
    uint32_t rng;
    float    prev_white;
} emg_synth_t;

/** Returns false for invalid config (fs <= 0, seed 0, clip_low >= clip_high when enabled). */
bool emg_synth_init(emg_synth_t *s, const emg_synth_config_t *cfg);

/** Produce sample n and advance. */
void emg_synth_next(emg_synth_t *s, emg_synth_sample_t *out);

/** Burst envelope (0..1) at time t: raised-cosine ramps, 1 in the flat part. */
float emg_synth_burst_envelope(const emg_synth_config_t *cfg, double t_s, float *out_amplitude);

#endif /* EMG_SYNTH_H */
