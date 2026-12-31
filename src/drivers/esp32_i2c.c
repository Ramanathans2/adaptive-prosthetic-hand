/** @file esp32_i2c.c - shared I2C bus and ADS1115 driver */
#include "drivers/esp32_internal.h"
#ifdef ESP_PLATFORM
#include "esp_rom_sys.h"
#include "esp_timer.h"

#define I2C_TIMEOUT_MS 5

static int s_sda = -1, s_scl = -1;
static uint32_t s_clock = 400000;
static i2c_master_bus_handle_t s_bus;
static i2c_master_dev_handle_t s_ads;
static ads1115_config_t s_cfg;
static ads1115_status_t s_status = ADS1115_STATUS_READY;

void esp32_i2c_configure(int sda_pin, int scl_pin, uint32_t clock_hz) { s_sda = sda_pin; s_scl = scl_pin; s_clock = clock_hz; }

hal_status_t esp32_i2c_add_device(uint8_t address, i2c_master_dev_handle_t *out) {
    if (s_sda < 0 || s_scl < 0) return HAL_ERR_NOT_INITIALIZED;
    if (!s_bus) {
        i2c_master_bus_config_t b = { .i2c_port = -1, .sda_io_num = (gpio_num_t)s_sda, .scl_io_num = (gpio_num_t)s_scl,
                                      .clk_source = I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt = 7, .flags.enable_internal_pullup = true };
        esp_err_t e = i2c_new_master_bus(&b, &s_bus);
        if (e != ESP_OK) { s_bus = NULL; return esp32_status(e); }
    }
    if (i2c_master_probe(s_bus, address, 20) != ESP_OK) return HAL_ERR_IO;   /* nothing answers there */
    i2c_device_config_t d = { .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = address, .scl_speed_hz = s_clock };
    return esp32_status(i2c_master_bus_add_device(s_bus, &d, out));
}

static hal_status_t ads_init(const ads1115_config_t *config) {
    if ((unsigned)config->gain > 5u || (unsigned)config->rate > 7u) return HAL_ERR_INVALID_ARG;
    s_cfg = *config;
    return s_ads ? HAL_OK : esp32_i2c_add_device(config->i2c_address, &s_ads);
}

static hal_status_t ads_read_raw(uint8_t channel, int16_t *out_raw) {
    static const uint16_t SPS[] = { 8, 16, 32, 64, 128, 250, 475, 860 };
    uint16_t cfg = (uint16_t)(0x8000u | ((4u + channel) << 12) | ((unsigned)s_cfg.gain << 9) | 0x0100u | ((unsigned)s_cfg.rate << 5) | 3u);
    uint8_t start[3] = { 1, (uint8_t)(cfg >> 8), (uint8_t)cfg }, reg = 1, rx[2];
    uint32_t wait_us = 1000000u / SPS[s_cfg.rate];
    s_status = ADS1115_STATUS_ERROR;
    if (i2c_master_transmit(s_ads, start, 3, I2C_TIMEOUT_MS) != ESP_OK) return HAL_ERR_IO;
    esp_rom_delay_us(wait_us);
    for (int64_t t0 = esp_timer_get_time();;) {     /* the chip's clock may be 10 % slow */
        if (i2c_master_transmit_receive(s_ads, &reg, 1, rx, 2, I2C_TIMEOUT_MS) != ESP_OK) return HAL_ERR_IO;
        if (rx[0] & 0x80) break;
        if (esp_timer_get_time() - t0 > (int64_t)wait_us) return HAL_ERR_TIMEOUT;
    }
    reg = 0;
    if (i2c_master_transmit_receive(s_ads, &reg, 1, rx, 2, I2C_TIMEOUT_MS) != ESP_OK) return HAL_ERR_IO;
    *out_raw = (int16_t)((rx[0] << 8) | rx[1]);
    s_status = ADS1115_STATUS_READY;
    return HAL_OK;
}

static hal_status_t ads_read_mv(uint8_t channel, float *out_mv) {
    static const float FULL[] = { 6144.0f, 4096.0f, 2048.0f, 1024.0f, 512.0f, 256.0f };
    int16_t raw;
    hal_status_t res = ads_read_raw(channel, &raw);
    if (res == HAL_OK) *out_mv = (float)raw * FULL[s_cfg.gain] / 32768.0f;
    return res;
}

static hal_status_t ads_status(ads1115_status_t *out) { *out = s_status; return HAL_OK; }
static hal_status_t ads_deinit(void) {
    if (s_ads) i2c_master_bus_rm_device(s_ads);
    s_ads = NULL;
    return HAL_OK;
}

const hal_ads1115_interface_t *esp32_ads1115_get_interface(void) {
    static const hal_ads1115_interface_t I = { ads_init, ads_read_raw, ads_read_mv, ads_status, ads_deinit };
    return &I;
}
#endif
