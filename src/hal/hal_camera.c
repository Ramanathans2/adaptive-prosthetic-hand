/**
 * @file hal_camera.c
 * @brief Camera Hardware Abstraction Layer dispatcher
 */

#include "hal/hal_camera.h"

static const hal_camera_interface_t *s_driver = NULL;
static bool s_initialized = false;

hal_status_t hal_camera_register_driver(const hal_camera_interface_t *driver) {
    if (!driver || !driver->init || !driver->capture_frame || !driver->release_frame) {
        return HAL_ERR_INVALID_ARG;
    }
    s_driver = driver;
    return HAL_OK;
}

hal_status_t hal_camera_init(const camera_config_t *config) {
    if (!s_driver) return HAL_ERR_NOT_INITIALIZED;
    if (!config) return HAL_ERR_INVALID_ARG;
    hal_status_t res = s_driver->init(config);
    if (res == HAL_OK) s_initialized = true;
    return res;
}

hal_status_t hal_camera_capture_frame(camera_frame_t **out_frame) {
    if (!s_driver || !s_initialized) return HAL_ERR_NOT_INITIALIZED;
    if (!out_frame) return HAL_ERR_INVALID_ARG;
    return s_driver->capture_frame(out_frame);
}

hal_status_t hal_camera_release_frame(camera_frame_t *frame) {
    if (!s_driver || !s_initialized) return HAL_ERR_NOT_INITIALIZED;
    if (!frame) return HAL_ERR_INVALID_ARG;
    return s_driver->release_frame(frame);
}

hal_status_t hal_camera_deinit(void) {
    if (!s_driver || !s_initialized) return HAL_ERR_NOT_INITIALIZED;
    hal_status_t res = HAL_OK;
    if (s_driver->deinit) {
        res = s_driver->deinit();
    }
    s_initialized = false;
    return res;
}
