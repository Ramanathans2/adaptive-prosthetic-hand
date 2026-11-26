/**
 * @file hal_ads1115.h
 * @brief Hardware Abstraction Layer interface for ADS1115 4-Channel I2C ADC
 * 
 * Dedicated interface for reading FSR channels A0–A3 over I2C.
 * Address is fully configurable (default 0x48 when ADDR pin grounded).
 */

#ifndef HAL_ADS1115_H
#define HAL_ADS1115_H

#ifdef __cplusplus
extern "C" {
#endif

#include "hal_common.h"

#define ADS1115_CHANNEL_COUNT 4
#define ADS1115_DEFAULT_I2C_ADDR 0x48

/**
 * @brief ADS1115 Programmable Gain Amplifier (PGA) Full Scale Range
 */
typedef enum {
    ADS1115_FSR_6_144V = 0, /**< +/- 6.144V */
    ADS1115_FSR_4_096V = 1, /**< +/- 4.096V */
    ADS1115_FSR_2_048V = 2, /**< +/- 2.048V */
    ADS1115_FSR_1_024V = 3, /**< +/- 1.024V */
    ADS1115_FSR_0_512V = 4, /**< +/- 0.512V */
    ADS1115_FSR_0_256V = 5  /**< +/- 0.256V */
} ads1115_fsr_t;

/**
 * @brief ADS1115 Data Rate (Samples Per Second)
 */
typedef enum {
    ADS1115_DR_8_SPS   = 0,
    ADS1115_DR_16_SPS  = 1,
    ADS1115_DR_32_SPS  = 2,
    ADS1115_DR_64_SPS  = 3,
    ADS1115_DR_128_SPS = 4, /**< Default 128 SPS */
    ADS1115_DR_250_SPS = 5,
    ADS1115_DR_475_SPS = 6,
    ADS1115_DR_860_SPS = 7
} ads1115_rate_t;

/**
 * @brief Conversion status
 */
typedef enum {
    ADS1115_STATUS_READY = 0, /**< Conversion complete and data valid */
    ADS1115_STATUS_BUSY  = 1, /**< ADC conversion in progress */
    ADS1115_STATUS_ERROR = 2  /**< I2C transmission or NACK error */
} ads1115_status_t;

/**
 * @brief Configuration settings for ADS1115
 */
typedef struct {
    uint8_t i2c_address;      /**< 7-bit I2C address (default 0x48) */
    uint32_t i2c_clock_speed; /**< I2C bus clock in Hz (e.g. 100000 or 400000) */
    ads1115_fsr_t gain;       /**< Programmable gain setting */
    ads1115_rate_t rate;      /**< Conversion data rate */
} ads1115_config_t;

/**
 * @brief Function pointer table defining the ADS1115 HAL interface
 */
typedef struct {
    hal_status_t (*init)(const ads1115_config_t *config);
    hal_status_t (*read_channel_raw)(uint8_t channel, int16_t *out_raw);
    hal_status_t (*read_channel_mv)(uint8_t channel, float *out_mv);
    hal_status_t (*get_status)(ads1115_status_t *out_status);
    hal_status_t (*deinit)(void);
} hal_ads1115_interface_t;

/* Global driver management */
hal_status_t hal_ads1115_register_driver(const hal_ads1115_interface_t *driver);
hal_status_t hal_ads1115_init(const ads1115_config_t *config);
hal_status_t hal_ads1115_read_channel_raw(uint8_t channel, int16_t *out_raw);
hal_status_t hal_ads1115_read_channel_mv(uint8_t channel, float *out_mv);
hal_status_t hal_ads1115_get_status(ads1115_status_t *out_status);
hal_status_t hal_ads1115_deinit(void);

#ifdef __cplusplus
}
#endif

#endif /* HAL_ADS1115_H */
