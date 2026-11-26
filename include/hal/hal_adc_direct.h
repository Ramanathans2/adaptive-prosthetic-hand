/**
 * @file hal_adc_direct.h
 * @brief Hardware Abstraction Layer interface for direct on-chip ADC
 * 
 * Used for reading the fifth FSR channel (Pinky) and auxiliary voltage sensing.
 * Keeps physical pin and electrical characteristics configurable.
 */

#ifndef HAL_ADC_DIRECT_H
#define HAL_ADC_DIRECT_H

#ifdef __cplusplus
extern "C" {
#endif

#include "hal_common.h"

/**
 * @brief Configuration for direct ADC channel
 */
typedef struct {
    uint8_t resolution_bits;    /**< ADC resolution (e.g. 12 bits) */
    float vref_mv;              /**< Reference voltage in millivolts (e.g. 3300 mV) */
    uint32_t sampling_rate_hz;  /**< Sampling frequency in Hz */
} adc_direct_config_t;

/**
 * @brief Function pointer table defining Direct ADC HAL interface
 */
typedef struct {
    hal_status_t (*init)(const adc_direct_config_t *config);
    hal_status_t (*read_raw)(uint16_t *out_raw);
    hal_status_t (*read_voltage_mv)(float *out_mv);
    hal_status_t (*deinit)(void);
} hal_adc_direct_interface_t;

/* Global driver management */
hal_status_t hal_adc_direct_register_driver(const hal_adc_direct_interface_t *driver);
hal_status_t hal_adc_direct_init(const adc_direct_config_t *config);
hal_status_t hal_adc_direct_read_raw(uint16_t *out_raw);
hal_status_t hal_adc_direct_read_voltage_mv(float *out_mv);
hal_status_t hal_adc_direct_deinit(void);

#ifdef __cplusplus
}
#endif

#endif /* HAL_ADC_DIRECT_H */
