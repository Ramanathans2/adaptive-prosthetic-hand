/** @file esp32_adc.c - on-chip ADC: EMG sampling, pinky force sensor, battery */
#include "drivers/esp32_internal.h"
#ifdef ESP_PLATFORM
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"

static adc_oneshot_unit_handle_t s_unit;
static adc_cali_handle_t s_cali[SOC_ADC_MAX_CHANNEL_NUM];
static bool s_ready[SOC_ADC_MAX_CHANNEL_NUM];

static hal_status_t to_channel(int pin, adc_channel_t *ch) {
    adc_unit_t unit;
    if (pin < 0) return HAL_ERR_NOT_INITIALIZED;
    if (adc_oneshot_io_to_channel(pin, &unit, ch) != ESP_OK || unit != ADC_UNIT_1) return HAL_ERR_NOT_SUPPORTED;
    return HAL_OK;
}

hal_status_t esp32_adc_prepare(int pin) {
    adc_channel_t ch;
    hal_status_t res = to_channel(pin, &ch);
    if (res != HAL_OK || s_ready[ch]) return res;
    if (!s_unit) {
        adc_oneshot_unit_init_cfg_t u = { .unit_id = ADC_UNIT_1 };
        if (adc_oneshot_new_unit(&u, &s_unit) != ESP_OK) { s_unit = NULL; return HAL_ERR_IO; }
    }
    adc_oneshot_chan_cfg_t c = { .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_12 };
    if (adc_oneshot_config_channel(s_unit, ch, &c) != ESP_OK) return HAL_ERR_IO;
#if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
    adc_cali_curve_fitting_config_t k = { .unit_id = ADC_UNIT_1, .chan = ch, .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_12 };
    if (adc_cali_create_scheme_curve_fitting(&k, &s_cali[ch]) != ESP_OK) s_cali[ch] = NULL;
#elif ADC_CALI_SCHEME_LINE_FITTING_SUPPORTED
    adc_cali_line_fitting_config_t k = { .unit_id = ADC_UNIT_1, .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_12 };
    if (adc_cali_create_scheme_line_fitting(&k, &s_cali[ch]) != ESP_OK) s_cali[ch] = NULL;
#endif
    s_ready[ch] = true;
    return HAL_OK;
}

hal_status_t esp32_adc_read(int pin, int *out_raw, float *out_mv) {
    adc_channel_t ch;
    int raw, mv;
    hal_status_t res = to_channel(pin, &ch);
    if (res != HAL_OK) return res;
    if (!s_ready[ch]) return HAL_ERR_NOT_INITIALIZED;
    if (adc_oneshot_read(s_unit, ch, &raw) != ESP_OK) return HAL_ERR_IO;
    if (!s_cali[ch] || adc_cali_raw_to_voltage(s_cali[ch], raw, &mv) != ESP_OK) mv = raw * 3300 / 4095; /* chip without calibration data */
    if (out_raw) *out_raw = raw;
    if (out_mv) *out_mv = (float)mv;
    return HAL_OK;
}

hal_status_t esp32_adc_read_mv(int pin, float *out_mv) {
    hal_status_t res = esp32_adc_prepare(pin);
    return res == HAL_OK ? esp32_adc_read(pin, NULL, out_mv) : res;
}

/* ---- pinky force sensor ---- */
static int s_direct_pin = -1;
void esp32_adc_direct_configure(int adc_pin) { s_direct_pin = adc_pin; }
static hal_status_t direct_init(const adc_direct_config_t *c) { return c->resolution_bits == 12 ? esp32_adc_prepare(s_direct_pin) : HAL_ERR_NOT_SUPPORTED; }
static hal_status_t direct_raw(uint16_t *out) {
    int raw;
    hal_status_t res = esp32_adc_read(s_direct_pin, &raw, NULL);
    if (res == HAL_OK) *out = (uint16_t)raw;
    return res;
}
static hal_status_t direct_mv(float *out) { return esp32_adc_read(s_direct_pin, NULL, out); }
static hal_status_t direct_deinit(void) { return HAL_OK; }
const hal_adc_direct_interface_t *esp32_adc_direct_get_interface(void) {
    static const hal_adc_direct_interface_t I = { direct_init, direct_raw, direct_mv, direct_deinit };
    return &I;
}

/* ---- EMG: a periodic timer samples into a queue, the control loop empties it ---- */
#define EMG_QUEUE 256u
static int s_emg_pin = -1;
static emg_sample_t s_queue[EMG_QUEUE];
static uint32_t s_head, s_count;
static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
static esp_timer_handle_t s_timer;
static emg_status_t s_emg_status = EMG_STATUS_OK;

void esp32_emg_configure(int adc_pin) { s_emg_pin = adc_pin; }

static void emg_sample_now(void *arg) {
    (void)arg;
    int raw = 0;
    emg_sample_t s = { .timestamp_us = (hal_timestamp_us_t)esp_timer_get_time(), .status = EMG_STATUS_OK };
    if (esp32_adc_read(s_emg_pin, &raw, &s.voltage_mv) != HAL_OK) s.status = EMG_STATUS_ERROR;
    else if (raw <= 0 || raw >= 4095) s.status = EMG_STATUS_NOISE_SATURATED;
    s.raw_counts = raw;
    portENTER_CRITICAL(&s_lock);
    s_emg_status = s.status;
    s_queue[s_head] = s;                        /* when full, the oldest sample is lost: seen as a time gap */
    s_head = (s_head + 1u) % EMG_QUEUE;
    if (s_count < EMG_QUEUE) s_count++;
    portEXIT_CRITICAL(&s_lock);
}

static hal_status_t emg_deinit(void) {
    if (s_timer) { esp_timer_stop(s_timer); esp_timer_delete(s_timer); s_timer = NULL; }
    s_head = s_count = 0;
    return HAL_OK;
}

static hal_status_t emg_init(const emg_config_t *c) {
    if (c->sampling_rate_hz == 0 || c->sampling_rate_hz > 2000 || c->adc_resolution_bits != 12) return HAL_ERR_NOT_SUPPORTED;
    hal_status_t res = esp32_adc_prepare(s_emg_pin);
    if (res != HAL_OK) return res;
    emg_deinit();
    esp_timer_create_args_t t = { .callback = emg_sample_now, .name = "emg", .skip_unhandled_events = true };
    if (esp_timer_create(&t, &s_timer) != ESP_OK) return HAL_ERR_IO;
    return esp32_status(esp_timer_start_periodic(s_timer, 1000000u / c->sampling_rate_hz));
}

static hal_status_t emg_read(emg_sample_t *out) {
    hal_status_t res = HAL_ERR_TIMEOUT;
    portENTER_CRITICAL(&s_lock);
    if (s_count) { *out = s_queue[(s_head + EMG_QUEUE - s_count) % EMG_QUEUE]; s_count--; res = HAL_OK; }
    portEXIT_CRITICAL(&s_lock);
    return res;
}
static hal_status_t emg_status(emg_status_t *out) { *out = s_emg_status; return HAL_OK; }
static hal_status_t emg_mode(emg_mode_t m) { (void)m; return HAL_OK; }   /* the mode only changes the filtering */
const hal_emg_interface_t *esp32_emg_get_interface(void) {
    static const hal_emg_interface_t I = { emg_init, emg_read, emg_status, emg_mode, emg_deinit };
    return &I;
}
#endif
