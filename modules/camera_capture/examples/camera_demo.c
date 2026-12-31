/**
 * @file  camera_demo.c
 * @brief Captures a SYNTHETIC 96x96 checkerboard through the real HAL code.
 * No object recognition is performed: the TinyML module is not written yet.
 * Exit code 0 = every step behaved as expected.
 */
#include <stdio.h>
#include "config/system_config.h"
#include "mock/mock_camera.h"

#define EXPECT(expr, want) do { int got_ = (int)(expr); \
    printf("%-52s -> %d %s\n", #expr, got_, got_ == (int)(want) ? "(expected)" : "(UNEXPECTED)"); \
    if (got_ != (int)(want)) return 1; } while (0)

int main(void) {
    system_config_t cfg;
    camera_frame_t *frame = NULL, *second = NULL;

    EXPECT(system_config_get_default(&cfg), HAL_OK);
    EXPECT(hal_camera_register_driver(mock_camera_get_interface()), HAL_OK);
    EXPECT(hal_camera_init(&cfg.camera), HAL_OK);
    mock_camera_set_test_pattern(MOCK_CAM_PATTERN_CHECKERBOARD, 0);
    EXPECT(hal_camera_capture_frame(&frame), HAL_OK);
    printf("\nframe: %u x %u, %lu bytes, grayscale (SYNTHETIC checkerboard)\n",
           (unsigned)frame->width, (unsigned)frame->height, (unsigned long)frame->length);
    for (unsigned y = 4; y < frame->height; y += 8) {
        for (unsigned x = 2; x < frame->width; x += 4) putchar(frame->buffer[y * frame->width + x] > 127 ? '#' : '.');
        putchar('\n');
    }

    printf("\nFrame ownership and fault cases\n");
    EXPECT(hal_camera_capture_frame(&second), HAL_ERR_BUSY);
    EXPECT(hal_camera_release_frame(frame), HAL_OK);
    EXPECT(hal_camera_release_frame(frame), HAL_ERR_INVALID_ARG);
    mock_camera_simulate_frame_drop(true);
    EXPECT(hal_camera_capture_frame(&second), HAL_ERR_TIMEOUT);
    EXPECT(hal_camera_deinit(), HAL_OK);
    printf("DEMO RESULT: OK\n");
    return 0;
}
