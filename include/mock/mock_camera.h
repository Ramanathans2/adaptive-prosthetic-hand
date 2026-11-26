/**
 * @file mock_camera.h
 * @brief Desktop mock adapter for ESP32-CAM OV2640 Frame Capture
 */

#ifndef MOCK_CAMERA_H
#define MOCK_CAMERA_H

#ifdef __cplusplus
extern "C" {
#endif

#include "hal/hal_camera.h"

typedef enum {
    MOCK_CAM_PATTERN_SOLID       = 0,
    MOCK_CAM_PATTERN_GRADIENT    = 1,
    MOCK_CAM_PATTERN_CHECKERBOARD= 2,
    MOCK_CAM_PATTERN_CUSTOM      = 3
} mock_camera_pattern_t;

const hal_camera_interface_t* mock_camera_get_interface(void);
hal_status_t mock_camera_set_test_pattern(mock_camera_pattern_t pattern, uint8_t fill_value);
hal_status_t mock_camera_inject_frame_data(const uint8_t *data, size_t length);
hal_status_t mock_camera_simulate_frame_drop(bool drop);
void mock_camera_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* MOCK_CAMERA_H */
