/**
 * @file hal_emg.h
 * @brief Hardware Abstraction Layer interface for EMG signal acquisition
 * 
 * Supports both raw differential analog biopotential signals and
 * pre-conditioned analog envelopes. Does not assume physical GPIO.
 */

#ifndef HAL_EMG_H
#define HAL_EMG_H

#ifdef __cplusplus
extern "C" {
#endif

#include "hal_common.h"

/**
 * @brief Highest sampling rate representable with microsecond timestamps.
 *
 * emg_sample_t.timestamp_us has 1 us resolution, so above 1 MHz consecutive
 * samples can share a timestamp. hal_emg_init() (before calling the driver),
 * the mock driver, emg_acq_init(), the EMG pipeline and system_config_validate()
 * reject rates above this limit with HAL_ERR_OUT_OF_RANGE (2026-11-26, audit
 * defect D-D). No function signature or type of this interface changed.
 * This is a SOFTWARE validation limit, not a hardware capability.
 */
#define HAL_EMG_MAX_SAMPLING_RATE_HZ 1000000u

/**
 * @brief EMG signal acquisition mode
 */
typedef enum {
    EMG_MODE_RAW_DIFFERENTIAL = 0,    /**< High-rate raw biopotential signal requiring DSP filtering */
    EMG_MODE_CONDITIONED_ENVELOPE = 1 /**< Hardware-conditioned smoothed envelope signal */
} emg_mode_t;

/**
 * @brief EMG acquisition status flags
 */
typedef enum {
    EMG_STATUS_OK             = 0,  /**< Signal healthy and within valid range */
    EMG_STATUS_DISCONNECTED   = 1,  /**< Electrode lead-off or open circuit detected */
    EMG_STATUS_NOISE_SATURATED= 2,  /**< Signal saturated at supply rails (rail-to-rail) */
    EMG_STATUS_UNCALIBRATED   = 3,  /**< Baseline noise calibration not yet completed */
    EMG_STATUS_ERROR          = 4   /**< Underlying acquisition hardware error */
} emg_status_t;

/**
 * @brief EMG sample record
 */
typedef struct {
    int32_t raw_counts;               /**< Raw ADC conversion counts */
    float voltage_mv;                 /**< Converted voltage in millivolts */
    hal_timestamp_us_t timestamp_us;  /**< Sample capture timestamp in microseconds */
    emg_status_t status;              /**< Signal status at time of sample */
} emg_sample_t;

/**
 * @brief Configuration parameters for EMG acquisition
 */
typedef struct {
    emg_mode_t mode;                  /**< Signal mode (raw differential vs envelope) */
    uint32_t sampling_rate_hz;        /**< Sampling rate in Hz (e.g. 1000 Hz) */
    uint8_t adc_resolution_bits;      /**< ADC bit resolution (e.g. 12 bits) */
    float reference_voltage_mv;       /**< Full-scale ADC reference voltage in mV */
} emg_config_t;

/**
 * @brief Function pointer table defining the EMG HAL interface contract
 */
typedef struct {
    hal_status_t (*init)(const emg_config_t *config);
    hal_status_t (*read_sample)(emg_sample_t *out_sample);
    hal_status_t (*get_status)(emg_status_t *out_status);
    hal_status_t (*set_mode)(emg_mode_t mode);
    hal_status_t (*deinit)(void);
} hal_emg_interface_t;

/* Global driver management */
hal_status_t hal_emg_register_driver(const hal_emg_interface_t *driver);
hal_status_t hal_emg_init(const emg_config_t *config);
hal_status_t hal_emg_read_sample(emg_sample_t *out_sample);
hal_status_t hal_emg_get_status(emg_status_t *out_status);
hal_status_t hal_emg_set_mode(emg_mode_t mode);
hal_status_t hal_emg_deinit(void);

#ifdef __cplusplus
}
#endif

#endif /* HAL_EMG_H */
