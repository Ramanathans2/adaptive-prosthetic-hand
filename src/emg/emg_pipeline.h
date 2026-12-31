/**
 * @file    emg_pipeline.h
 * @module  EMG Processing (MOD-03): processing pipeline
 * @brief   Per-channel EMG processing with two explicitly selected modes:
 *
 *   EMG_PROCESS_RAW:
 *     x -> high-pass -> [notch] -> low-pass -> rectify -> MAV/RMS window -> envelope
 *   EMG_PROCESS_PRECONDITIONED (input is already an envelope):
 *     x -> envelope (pass-through). No filtering, no rectification, no window.
 *     Any further smoothing must be chosen once the real output type is
 *     confirmed (EQ-2); the configuration REJECTS filter or window settings
 *     in this mode instead of applying them silently.
 *
 * Every channel has its own filter states and window (independent DSP);
 * the physical acquisition path is currently limited to one channel.
 * Portable C99, no dynamic memory (window storage is caller-owned).
 * Docs: modules/emg_processing/SIGNAL_PROCESSING.md
 */
#ifndef EMG_PIPELINE_H
#define EMG_PIPELINE_H

#ifdef __cplusplus
extern "C" {
#endif

#include "emg/emg_biquad.h"
#include "emg/emg_envelope.h"

#define EMG_PIPELINE_MAX_CHANNELS 8u

typedef enum {
    EMG_PROCESS_RAW            = 0,
    EMG_PROCESS_PRECONDITIONED = 1
} emg_process_mode_t;

typedef enum {
    EMG_ENVELOPE_MAV = 0,
    EMG_ENVELOPE_RMS = 1
} emg_envelope_method_t;

typedef struct {
    emg_process_mode_t    mode;
    uint8_t               channel_count;     /**< 1 .. EMG_PIPELINE_MAX_CHANNELS             */
    double                fs_hz;             /**< sampling frequency (must match acquisition)  */
    /* ---- RAW mode only (must be zero / false in PRECONDITIONED mode) ---- */
    double                highpass_hz;       /**< removes DC offset and motion artefact        */
    double                highpass_q;
    bool                  notch_enabled;
    double                notch_hz;          /**< mains frequency: 50 or 60 (TODO EQ-2)         */
    double                notch_q;
    double                lowpass_hz;        /**< anti-noise upper band edge                    */
    double                lowpass_q;
    bool                  accept_near_nyquist; /**< must be set explicitly to allow f >= 0.4 fs */
    bool                  prime_on_first_sample; /**< start filters in DC steady state           */
    emg_envelope_method_t envelope_method;
    uint32_t              window_len;        /**< samples per MAV/RMS window                    */
    uint32_t              resync_interval;   /**< window resync period (pushes)                 */
    float                *window_storage;    /**< channel_count * window_len floats             */
    uint32_t              window_storage_len;
} emg_pipeline_config_t;

typedef struct {
    float input;       /**< sample as given                                 */
    float filtered;    /**< after HP / notch / LP (RAW) ; = input (PRECOND)   */
    float rectified;   /**< |filtered| (RAW) ; = input (PRECOND, not applied) */
    float mav;         /**< window MAV (RAW) ; 0 (PRECOND)                    */
    float rms;         /**< window RMS (RAW) ; 0 (PRECOND)                    */
    float envelope;    /**< selected MAV or RMS (RAW) ; = input (PRECOND)     */
    bool  valid;       /**< false: sample rejected, fields hold previous values,
                            or (numeric_fault) all-zero                           */
    bool  window_full; /**< RAW: window has len samples since start/reset       */
    bool  numeric_fault; /**< true: this sample overflowed the float arithmetic; the
                              channel was reset, valid = false, values are zero  */
} emg_pipeline_output_t;

typedef struct {
    emg_biquad_t hp, notch, lp;
    emg_window_t window;
    bool         primed;
    uint32_t     processed;  /**< valid samples processed     */
    uint32_t     skipped;    /**< invalid samples not processed */
    uint32_t     numeric_faults; /**< samples that produced a non-finite value (channel reset each time) */
    emg_pipeline_output_t last;
} emg_pipeline_channel_t;

typedef struct {
    emg_pipeline_config_t  cfg;
    emg_pipeline_channel_t ch[EMG_PIPELINE_MAX_CHANNELS];
    uint8_t                design_warnings; /**< OR of EMG_BIQUAD_WARN_* from all filters */
    bool                   initialized;
} emg_pipeline_t;

/**
 * Validate the configuration and initialise every channel.
 * @return HAL_OK;
 *   HAL_ERR_INVALID_ARG  NULL, bad mode/method, channel_count 0, window storage
 *                        missing or too small, window_len 0, highpass >= lowpass,
 *                        PRECONDITIONED with any RAW-only setting;
 *   HAL_ERR_NOT_SUPPORTED channel_count > EMG_PIPELINE_MAX_CHANNELS;
 *   HAL_ERR_OUT_OF_RANGE fs_hz invalid: zero, negative, NaN, +/-Inf, or above
 *                        HAL_EMG_MAX_SAMPLING_RATE_HZ (1 MHz);
 *                        a filter frequency/Q invalid, a designed stage that
 *                        fails the stability check after float rounding, or a
 *                        frequency >= 0.4*fs while accept_near_nyquist is false
 *                        (warning recorded in design_warnings).
 *   Low-frequency designs (f0 < 0.001*fs) are NOT rejected; they set
 *   EMG_BIQUAD_WARN_LOW_FREQUENCY in design_warnings.
 */
hal_status_t emg_pipeline_init(emg_pipeline_t *p, const emg_pipeline_config_t *cfg);

/**
 * Process one sample of channel `ch`. If `usable` is false or x is not
 * finite, no state is changed, out->valid is false and the other fields
 * repeat the previous output.
 * Numeric fault (RAW mode): if any filter stage, filter state or the
 * MAV/RMS becomes non-finite (finite but extreme input overflowing float),
 * the channel's filters and window are reset, numeric_faults is
 * incremented, and *out is all-zero with valid = false and
 * numeric_fault = true. The next usable sample restarts the channel as if
 * it were its first sample. Other channels are not affected.
 */
hal_status_t emg_pipeline_process(emg_pipeline_t *p, uint8_t ch, float x, bool usable,
                                  emg_pipeline_output_t *out);

/** Reset one channel's filters and window (e.g. after a long gap). */
hal_status_t emg_pipeline_reset_channel(emg_pipeline_t *p, uint8_t ch);

/** Mark the pipeline uninitialised (no hardware to release). */
void emg_pipeline_deinit(emg_pipeline_t *p);

#ifdef __cplusplus
}
#endif

#endif /* EMG_PIPELINE_H */
