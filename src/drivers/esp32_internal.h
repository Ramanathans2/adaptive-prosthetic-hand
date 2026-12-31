/** @file esp32_internal.h - helpers shared by the ESP32 drivers (not for applications) */
#ifndef ESP32_INTERNAL_H
#define ESP32_INTERNAL_H
#include "drivers/esp32_drivers.h"
#ifdef ESP_PLATFORM
#include "driver/i2c_master.h"
#include "esp_err.h"
static inline hal_status_t esp32_status(esp_err_t e) {
    return e == ESP_OK ? HAL_OK : e == ESP_ERR_INVALID_ARG ? HAL_ERR_INVALID_ARG : e == ESP_ERR_TIMEOUT ? HAL_ERR_TIMEOUT : HAL_ERR_IO;
}
/** Adds a device to the shared bus, creating the bus on first use. */
hal_status_t esp32_i2c_add_device(uint8_t address, i2c_master_dev_handle_t *out);
hal_status_t esp32_adc_prepare(int adc_pin);
hal_status_t esp32_adc_read(int adc_pin, int *out_raw, float *out_mv);
#endif
#endif
