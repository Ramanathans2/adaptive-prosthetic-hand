/**
 * @file mock_ads1115.h
 * @brief Desktop mock adapter for ADS1115 4-Channel I2C ADC
 */

#ifndef MOCK_ADS1115_H
#define MOCK_ADS1115_H

#ifdef __cplusplus
extern "C" {
#endif

#include "hal/hal_ads1115.h"

const hal_ads1115_interface_t* mock_ads1115_get_interface(void);
hal_status_t mock_ads1115_set_channel_mv(uint8_t channel, float millivolts);
hal_status_t mock_ads1115_set_channel_raw(uint8_t channel, int16_t raw_counts);
hal_status_t mock_ads1115_set_status(ads1115_status_t status);
hal_status_t mock_ads1115_simulate_i2c_nack(bool enable);
void mock_ads1115_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* MOCK_ADS1115_H */
