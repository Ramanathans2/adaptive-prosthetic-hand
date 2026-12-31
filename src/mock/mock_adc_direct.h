/**
 * @file mock_adc_direct.h
 * @brief Desktop mock adapter for Direct On-Chip ADC (5th FSR)
 */

#ifndef MOCK_ADC_DIRECT_H
#define MOCK_ADC_DIRECT_H

#ifdef __cplusplus
extern "C" {
#endif

#include "hal/hal_adc_direct.h"

const hal_adc_direct_interface_t* mock_adc_direct_get_interface(void);
hal_status_t mock_adc_direct_set_raw(uint16_t raw_counts);
hal_status_t mock_adc_direct_set_voltage_mv(float millivolts);
hal_status_t mock_adc_direct_simulate_disconnect(bool disconnected);
void mock_adc_direct_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* MOCK_ADC_DIRECT_H */
