/**
 * @file mock_camera.c
 * @brief Desktop mock adapter implementation for ESP32-CAM (OV2640)
 */

#include "mock/mock_camera.h"
#include <string.h>
#include <stdlib.h>

#define MOCK_CAM_MAX_BUFFER_SIZE (128 * 128 * 2)

static uint8_t s_frame_memory[MOCK_CAM_MAX_BUFFER_SIZE];
static camera_frame_t s_current_frame;
static camera_config_t s_config;
static mock_camera_pattern_t s_pattern = MOCK_CAM_PATTERN_GRADIENT;
static uint8_t s_fill_value = 128;
static bool s_simulate_drop = false;
/*
 * Frame ownership state. Exactly one frame buffer exists; it is either owned
 * by the driver (s_frame_in_use == false) or lent to the caller (true).
 * A release is accepted only for the pointer that was lent, only while it is
 * lent, and only while the camera is initialised. This rejects duplicate
 * releases, foreign pointers and releases after shutdown.
 */
static bool s_frame_in_use = false;
static bool s_initialized = false;

static size_t mock_camera_frame_bytes(const camera_config_t *cfg) {
    size_t bytes_per_pixel = (cfg->format == CAM_PIXFORMAT_RGB565) ? 2 : 1;
    return (size_t)cfg->width * (size_t)cfg->height * bytes_per_pixel;
}

static hal_status_t mock_camera_init_impl(const camera_config_t *config) {
    if (!config) return HAL_ERR_INVALID_ARG;
    if (config->width == 0 || config->height == 0) return HAL_ERR_INVALID_ARG;
    if (config->format != CAM_PIXFORMAT_GRAYSCALE &&
        config->format != CAM_PIXFORMAT_RGB565 &&
        config->format != CAM_PIXFORMAT_JPEG) {
        return HAL_ERR_INVALID_ARG;
    }
    /* Reject geometries the static buffer cannot hold instead of silently
     * truncating (which produced frames whose width*height disagreed with
     * length, and let the checkerboard fill overrun the buffer). */
    if (mock_camera_frame_bytes(config) > MOCK_CAM_MAX_BUFFER_SIZE) {
        return HAL_ERR_NOT_SUPPORTED;
    }
    memcpy(&s_config, config, sizeof(camera_config_t));
    s_frame_in_use = false;
    s_simulate_drop = false;
    s_initialized = true;
    return HAL_OK;
}

static hal_status_t mock_camera_capture_frame_impl(camera_frame_t **out_frame) {
    if (!out_frame) return HAL_ERR_INVALID_ARG;
    if (!s_initialized) return HAL_ERR_NOT_INITIALIZED;
    if (s_simulate_drop) return HAL_ERR_TIMEOUT;
    if (s_frame_in_use) return HAL_ERR_BUSY;

    size_t frame_bytes = mock_camera_frame_bytes(&s_config);

    /* Fill pattern */
    switch (s_pattern) {
        case MOCK_CAM_PATTERN_SOLID:
            memset(s_frame_memory, s_fill_value, frame_bytes);
            break;
        case MOCK_CAM_PATTERN_GRADIENT:
            for (size_t i = 0; i < frame_bytes; i++) {
                s_frame_memory[i] = (uint8_t)(i % 256);
            }
            break;
        case MOCK_CAM_PATTERN_CHECKERBOARD:
            /* One value per pixel; bounded by frame_bytes (validated in init). */
            for (size_t y = 0; y < s_config.height; y++) {
                for (size_t x = 0; x < s_config.width; x++) {
                    size_t idx = y * (size_t)s_config.width + x;
                    if (idx >= frame_bytes) break;
                    s_frame_memory[idx] = ((x / 8 + y / 8) % 2 == 0) ? 0 : 255;
                }
            }
            break;
        case MOCK_CAM_PATTERN_CUSTOM:
            /* Preserved existing custom buffer */
            break;
    }

    s_current_frame.buffer = s_frame_memory;
    s_current_frame.length = frame_bytes;
    s_current_frame.width = s_config.width;
    s_current_frame.height = s_config.height;
    s_current_frame.format = s_config.format;
    s_current_frame.timestamp = 1000000ULL;

    s_frame_in_use = true;
    *out_frame = &s_current_frame;
    return HAL_OK;
}

static hal_status_t mock_camera_release_frame_impl(camera_frame_t *frame) {
    if (!frame || frame != &s_current_frame) return HAL_ERR_INVALID_ARG;
    if (!s_initialized) return HAL_ERR_NOT_INITIALIZED;
    if (!s_frame_in_use) return HAL_ERR_INVALID_ARG; /* duplicate / stale release */
    s_frame_in_use = false;
    return HAL_OK;
}

static hal_status_t mock_camera_deinit_impl(void) {
    /* Shutdown reclaims any lent frame; later releases of it are rejected. */
    s_frame_in_use = false;
    s_initialized = false;
    return HAL_OK;
}

static const hal_camera_interface_t s_mock_camera_driver = {
    .init          = mock_camera_init_impl,
    .capture_frame = mock_camera_capture_frame_impl,
    .release_frame = mock_camera_release_frame_impl,
    .deinit        = mock_camera_deinit_impl
};

const hal_camera_interface_t* mock_camera_get_interface(void) {
    return &s_mock_camera_driver;
}

hal_status_t mock_camera_set_test_pattern(mock_camera_pattern_t pattern, uint8_t fill_value) {
    s_pattern = pattern;
    s_fill_value = fill_value;
    return HAL_OK;
}

hal_status_t mock_camera_inject_frame_data(const uint8_t *data, size_t length) {
    if (!data || length == 0) return HAL_ERR_INVALID_ARG;
    if (length > MOCK_CAM_MAX_BUFFER_SIZE) length = MOCK_CAM_MAX_BUFFER_SIZE;
    memcpy(s_frame_memory, data, length);
    s_pattern = MOCK_CAM_PATTERN_CUSTOM;
    return HAL_OK;
}

hal_status_t mock_camera_simulate_frame_drop(bool drop) {
    s_simulate_drop = drop;
    return HAL_OK;
}

void mock_camera_reset(void) {
    s_pattern = MOCK_CAM_PATTERN_GRADIENT;
    s_fill_value = 128;
    s_simulate_drop = false;
    s_frame_in_use = false;
    /* s_initialized intentionally untouched: it mirrors the HAL init state. */
}
