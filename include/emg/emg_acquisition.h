/**
 * @file    emg_acquisition.h
 * @module  EMG Processing (MOD-03): acquisition layer
 * @brief   Reads EMG samples through the existing HAL (hal_emg_read_sample),
 *          validates them, numbers them, and stores them in a caller-owned
 *          ring buffer.
 *
 * Responsibilities:
 *   - Initialise the EMG HAL with a caller-supplied emg_config_t.
 *   - Validate every sample: HAL status, finite voltage, raw counts within
 *     the configured ADC resolution, timestamp order and spacing.
 *   - Assign a monotonically increasing acquisition index to every sample.
 *   - Keep statistics (valid/invalid, duplicates, gaps, overruns, ...).
 *   - Never allocate memory: the ring buffer is supplied by the caller.
 *
 * NOT done here: unit conversion (the driver fills voltage_mv), filtering,
 * calibration, activation detection.
 *
 * Channel limitation: the HAL interface reads ONE channel. channel_count
 * must be 1; larger values return HAL_ERR_NOT_SUPPORTED until a reviewed
 * HAL extension exists (six electrodes + reference does NOT imply six
 * independent channels, EQ-2).
 *
 * Usage: emg_acq_init -> repeat { emg_acq_poll ; emg_acq_pop ... } -> emg_acq_deinit
 * Docs:  modules/emg_processing/README.md
 */
#ifndef EMG_ACQUISITION_H
#define EMG_ACQUISITION_H

#ifdef __cplusplus
extern "C" {
#endif

#include "hal/hal_emg.h"

/** Physical acquisition channels supported by the current HAL interface. */
#define EMG_ACQ_MAX_CHANNELS 1u

/** Per-sample validation flags (bitmask in emg_acq_record_t.flags). */
#define EMG_ACQ_FLAG_STATUS_NOT_OK   0x01u /**< HAL status != EMG_STATUS_OK                       */
#define EMG_ACQ_FLAG_NON_FINITE      0x02u /**< voltage_mv is NaN or +/-Inf                      */
#define EMG_ACQ_FLAG_COUNTS_RANGE    0x04u /**< raw_counts outside the configured ADC range      */
#define EMG_ACQ_FLAG_DUPLICATE_TS    0x08u /**< timestamp equal to the previous sample's         */
#define EMG_ACQ_FLAG_OUT_OF_ORDER_TS 0x10u /**< timestamp earlier than the previous sample's     */
#define EMG_ACQ_FLAG_GAP_BEFORE      0x20u /**< interval > (1 + tol) * period: samples missing    */
#define EMG_ACQ_FLAG_EARLY           0x40u /**< 0 < interval < (1 - tol) * period: timing jitter  */
#define EMG_ACQ_FLAG_RESYNC          0x80u /**< this sample completed a timestamp re-synchronisation
                                                (it is also OUT_OF_ORDER and therefore not usable) */

/** Allowed range for emg_acq_config_t.resync_samples. */
#define EMG_ACQ_RESYNC_SAMPLES_MIN 2u
#define EMG_ACQ_RESYNC_SAMPLES_MAX 255u

/** Flags that make a sample unusable as a signal value. Timing flags
 *  (GAP_BEFORE, EARLY) describe the stream, not the value itself. */
#define EMG_ACQ_REJECT_MASK (EMG_ACQ_FLAG_STATUS_NOT_OK | EMG_ACQ_FLAG_NON_FINITE | \
                             EMG_ACQ_FLAG_COUNTS_RANGE | EMG_ACQ_FLAG_DUPLICATE_TS | \
                             EMG_ACQ_FLAG_OUT_OF_ORDER_TS)

/** One validated sample as stored in the ring buffer. */
typedef struct {
    emg_sample_t sample;   /**< exactly what the HAL returned                   */
    uint32_t     index;    /**< acquisition index: 0, 1, 2, ... per read sample  */
    uint32_t     missing_before; /**< estimated samples lost before this one     */
    uint8_t      flags;    /**< EMG_ACQ_FLAG_* bitmask                           */
} emg_acq_record_t;

/** Acquisition configuration. */
typedef struct {
    emg_config_t      hal_config;         /**< passed unchanged to hal_emg_init()             */
    uint8_t           channel_count;      /**< must be 1 (EMG_ACQ_MAX_CHANNELS)               */
    bool              signed_counts;      /**< false: 0..2^bits-1; true: -2^(bits-1)..2^(bits-1)-1 */
    float             timing_tolerance;   /**< fraction of one period, 0 < tol < 1 (e.g. 0.5) */
    uint8_t           resync_samples;     /**< consecutive, mutually consistent backward samples
                                               required to re-anchor the timestamp reference
                                               (EMG_ACQ_RESYNC_SAMPLES_MIN..MAX, e.g. 3)          */
    emg_acq_record_t *buffer;             /**< caller-owned ring buffer storage               */
    uint32_t          buffer_capacity;    /**< number of records in `buffer` (>= 1)           */
} emg_acq_config_t;

/** Running statistics since emg_acq_init(). */
typedef struct {
    uint32_t samples_read;        /**< successful HAL reads                         */
    uint32_t samples_valid;       /**< reads with no EMG_ACQ_REJECT_MASK flag        */
    uint32_t status_not_ok;
    uint32_t non_finite;
    uint32_t counts_out_of_range;
    uint32_t duplicate_timestamps;
    uint32_t out_of_order_timestamps;
    uint32_t gaps;                /**< number of GAP_BEFORE events                   */
    uint32_t missing_estimated;   /**< sum of missing_before                         */
    uint32_t early_samples;
    uint32_t buffer_overruns;     /**< oldest record overwritten because buffer full */
    uint32_t timestamp_resyncs;   /**< timestamp reference re-anchored after a backward discontinuity */
    uint32_t hal_errors;          /**< hal_emg_read_sample() returned an error       */
} emg_acq_stats_t;

/** Acquisition instance (caller-owned; treat fields as private). */
typedef struct {
    emg_acq_config_t   cfg;
    double             period_us;
    int32_t            counts_min;
    int32_t            counts_max;
    uint32_t           head;          /**< next write position          */
    uint32_t           count;         /**< records currently stored     */
    uint32_t           next_index;
    hal_timestamp_us_t last_timestamp;
    bool               have_last_timestamp;
    hal_timestamp_us_t cand_last_timestamp; /**< resync candidate: last backward sample */
    uint32_t           cand_count;          /**< consecutive consistent backward samples */
    bool               initialized;
    emg_acq_stats_t    stats;
} emg_acq_t;

/**
 * Validate the configuration, then initialise the EMG HAL.
 * The instance must be zero-initialised before its first init
 * (e.g. `emg_acq_t acq = {0};` or static storage); emg_acq_deinit()
 * returns it to that state, so it can be re-initialised.
 * @return HAL_OK; HAL_ERR_INVALID_ARG (NULL, no buffer, capacity 0, rate 0,
 *         bits outside 1..24, tolerance outside (0,1), channel_count 0,
 *         resync_samples outside 2..255);
 *         HAL_ERR_OUT_OF_RANGE (rate > HAL_EMG_MAX_SAMPLING_RATE_HZ);
 *         HAL_ERR_NOT_SUPPORTED (channel_count > 1);
 *         HAL_ERR_ALREADY_INIT (instance already initialised);
 *         otherwise the result of hal_emg_init().
 */
hal_status_t emg_acq_init(emg_acq_t *acq, const emg_acq_config_t *cfg);

/**
 * Read up to `max_samples` samples from the HAL, validate and store them.
 * A full buffer overwrites its oldest record (counted as an overrun).
 * Stops at the first HAL error and returns it; `*out_read` is still valid.
 */
hal_status_t emg_acq_poll(emg_acq_t *acq, uint32_t max_samples, uint32_t *out_read);

/** Remove the oldest record. HAL_ERR_TIMEOUT when the buffer is empty. */
hal_status_t emg_acq_pop(emg_acq_t *acq, emg_acq_record_t *out_record);

/** Records currently stored (0 if acq is NULL or not initialised). */
uint32_t emg_acq_available(const emg_acq_t *acq);

/** Copy the statistics. */
hal_status_t emg_acq_get_stats(const emg_acq_t *acq, emg_acq_stats_t *out_stats);

/** True when the record carries none of the EMG_ACQ_REJECT_MASK flags. */
bool emg_acq_record_is_usable(const emg_acq_record_t *record);

/** De-initialise the HAL and clear the instance. Safe to call again (returns NOT_INITIALIZED). */
hal_status_t emg_acq_deinit(emg_acq_t *acq);

#ifdef __cplusplus
}
#endif

#endif /* EMG_ACQUISITION_H */
