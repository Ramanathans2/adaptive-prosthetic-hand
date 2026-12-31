/** @file esp32_camera.c - OV2640 on the ESP32-CAM (AI-Thinker pin map) */
#ifdef ESP_PLATFORM
#include "sdkconfig.h"
#endif
#if defined(ESP_PLATFORM) && CONFIG_IDF_TARGET_ESP32
/* Espressif's header also defines a type called camera_config_t: rename theirs. */
#define camera_config_t espressif_camera_config_t
#include "esp_camera.h"
#undef camera_config_t
#include "drivers/esp32_drivers.h"

static camera_fb_t *s_fb;
static camera_frame_t s_frame;
static bool s_on;

static hal_status_t cam_init(const camera_config_t *c) {
    if (c->width != 96 || c->height != 96 || c->format != CAM_PIXFORMAT_GRAYSCALE) return HAL_ERR_NOT_SUPPORTED;
    espressif_camera_config_t e = {
        .pin_pwdn = 32, .pin_reset = -1, .pin_xclk = 0, .pin_sccb_sda = 26, .pin_sccb_scl = 27,
        .pin_d7 = 35, .pin_d6 = 34, .pin_d5 = 39, .pin_d4 = 36, .pin_d3 = 21, .pin_d2 = 19, .pin_d1 = 18, .pin_d0 = 5,
        .pin_vsync = 25, .pin_href = 23, .pin_pclk = 22, .xclk_freq_hz = 20000000,
        .ledc_timer = LEDC_TIMER_0, .ledc_channel = LEDC_CHANNEL_0, .pixel_format = PIXFORMAT_GRAYSCALE,
        .frame_size = FRAMESIZE_96X96, .fb_count = 1, .fb_location = CAMERA_FB_IN_DRAM, .grab_mode = CAMERA_GRAB_WHEN_EMPTY };
    s_on = esp_camera_init(&e) == ESP_OK;
    return s_on ? HAL_OK : HAL_ERR_IO;
}
static hal_status_t cam_capture(camera_frame_t **out) {
    if (!s_on) return HAL_ERR_NOT_INITIALIZED;
    if (s_fb) return HAL_ERR_BUSY;
    s_fb = esp_camera_fb_get();
    if (!s_fb) return HAL_ERR_TIMEOUT;
    s_frame.buffer = s_fb->buf;
    s_frame.length = s_fb->len;
    s_frame.width = (uint16_t)s_fb->width;
    s_frame.height = (uint16_t)s_fb->height;
    s_frame.format = CAM_PIXFORMAT_GRAYSCALE;
    s_frame.timestamp = (hal_timestamp_us_t)s_fb->timestamp.tv_sec * 1000000u + (hal_timestamp_us_t)s_fb->timestamp.tv_usec;
    *out = &s_frame;
    return HAL_OK;
}
static hal_status_t cam_release(camera_frame_t *f) {
    if (f != &s_frame || !s_fb) return HAL_ERR_INVALID_ARG;
    esp_camera_fb_return(s_fb);
    s_fb = NULL;
    return HAL_OK;
}
static hal_status_t cam_deinit(void) {
    if (s_fb) cam_release(&s_frame);
    s_on = false;
    return esp_camera_deinit() == ESP_OK ? HAL_OK : HAL_ERR_IO;
}
const hal_camera_interface_t *esp32_camera_get_interface(void) {
    static const hal_camera_interface_t I = { cam_init, cam_capture, cam_release, cam_deinit };
    return &I;
}
#else
#include "drivers/esp32_drivers.h"
const hal_camera_interface_t *esp32_camera_get_interface(void) { return NULL; }
#endif
