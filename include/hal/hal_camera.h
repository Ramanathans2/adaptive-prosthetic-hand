/**
 * @file hal_camera.h
 * @brief Hardware Abstraction Layer interface for ESP32-CAM (OV2640)
 * 
 * Frame acquisition abstraction, buffer management, and pixel metadata.
 */

#ifndef HAL_CAMERA_H
#define HAL_CAMERA_H

#ifdef __cplusplus
extern "C" {
#endif

#include "hal_common.h"

/**
 * @brief Camera pixel format types
 */
typedef enum {
    CAM_PIXFORMAT_GRAYSCALE = 0,  /**< 1 byte per pixel (ideal for lightweight TinyML) */
    CAM_PIXFORMAT_RGB565    = 1,  /**< 2 bytes per pixel (Red 5, Green 6, Blue 5) */
    CAM_PIXFORMAT_JPEG      = 2   /**< Compressed JPEG stream */
} camera_pixformat_t;

/**
 * @brief Frame buffer descriptor
 */
typedef struct {
    uint8_t *buffer;              /**< Pointer to image memory buffer */
    size_t length;                /**< Length of buffer in bytes */
    uint16_t width;               /**< Frame width in pixels */
    uint16_t height;              /**< Frame height in pixels */
    camera_pixformat_t format;    /**< Pixel format */
    hal_timestamp_us_t timestamp; /**< Capture timestamp in microseconds */
} camera_frame_t;

/**
 * @brief Camera configuration parameters
 */
typedef struct {
    uint16_t width;               /**< Target capture width (e.g. 96) */
    uint16_t height;              /**< Target capture height (e.g. 96) */
    camera_pixformat_t format;    /**< Target capture format */
    uint8_t frame_count;          /**< Number of internal frame buffers */
} camera_config_t;

/**
 * @brief Function pointer table defining Camera HAL interface
 */
typedef struct {
    hal_status_t (*init)(const camera_config_t *config);
    hal_status_t (*capture_frame)(camera_frame_t **out_frame);
    hal_status_t (*release_frame)(camera_frame_t *frame);
    hal_status_t (*deinit)(void);
} hal_camera_interface_t;

/* Global driver management */
hal_status_t hal_camera_register_driver(const hal_camera_interface_t *driver);
hal_status_t hal_camera_init(const camera_config_t *config);
hal_status_t hal_camera_capture_frame(camera_frame_t **out_frame);
hal_status_t hal_camera_release_frame(camera_frame_t *frame);
hal_status_t hal_camera_deinit(void);

#ifdef __cplusplus
}
#endif

#endif /* HAL_CAMERA_H */
