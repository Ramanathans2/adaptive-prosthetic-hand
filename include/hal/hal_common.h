/**
 * @file hal_common.h
 * @brief Common types, return codes, and definitions for Adaptive Prosthetic Hand HAL
 * 
 * Hardware-independent common definitions shared across all HAL interfaces.
 */

#ifndef HAL_COMMON_H
#define HAL_COMMON_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/**
 * @brief Universal HAL status and error return codes
 */
typedef enum {
    HAL_OK                   =  0,  /**< Operation successful */
    HAL_ERR_GENERIC          = -1,  /**< Unspecified generic error */
    HAL_ERR_INVALID_ARG      = -2,  /**< Null pointer or out-of-range parameter */
    HAL_ERR_NOT_INITIALIZED  = -3,  /**< Subsystem or channel not initialized */
    HAL_ERR_ALREADY_INIT     = -4,  /**< Subsystem already initialized */
    HAL_ERR_TIMEOUT          = -5,  /**< Operation timed out */
    HAL_ERR_BUSY             = -6,  /**< Hardware or channel currently busy */
    HAL_ERR_OUT_OF_RANGE     = -7,  /**< Value exceeds configured min/max limits */
    HAL_ERR_IO               = -8,  /**< Underlying bus or communication IO failure */
    HAL_ERR_NOT_SUPPORTED    = -9,  /**< Requested mode or operation not supported */
    HAL_ERR_SAFETY_INTERLOCK = -10  /**< Operation blocked by active safety interlock */
} hal_status_t;

/**
 * @brief Timestamp structure in microseconds
 */
typedef uint64_t hal_timestamp_us_t;

/**
 * @brief Channel identifier for 5-finger prosthetic hand
 */
typedef enum {
    FINGER_THUMB  = 0,
    FINGER_INDEX  = 1,
    FINGER_MIDDLE = 2,
    FINGER_RING   = 3,
    FINGER_PINKY  = 4,
    FINGER_COUNT  = 5
} finger_channel_t;

#ifdef __cplusplus
}
#endif

#endif /* HAL_COMMON_H */
