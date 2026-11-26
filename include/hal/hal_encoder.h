/**
 * @file hal_encoder.h
 * @brief Hardware Abstraction Layer interface for 5-channel quadrature encoders
 * 
 * Supports 10 digital lines (EN1 & EN2 per motor) for position and speed tracking.
 */

#ifndef HAL_ENCODER_H
#define HAL_ENCODER_H

#ifdef __cplusplus
extern "C" {
#endif

#include "hal_common.h"

#define HAL_ENCODER_CHANNEL_COUNT 5

/**
 * @brief Encoder rotation direction
 */
typedef enum {
    ENCODER_DIR_STOPPED = 0,
    ENCODER_DIR_FORWARD = 1,
    ENCODER_DIR_REVERSE = -1
} encoder_direction_t;

/**
 * @brief Encoder channel configuration
 */
typedef struct {
    uint32_t counts_per_revolution; /**< Total pulses per full revolution (CPR) */
    float gear_ratio;               /**< Gearbox reduction ratio (e.g. 100.0f) */
    bool invert_direction;          /**< Invert count polarity if phases swapped */
} encoder_config_t;

/**
 * @brief Encoder channel telemetry record
 */
typedef struct {
    int32_t total_ticks;            /**< Cumulative position tick counter */
    encoder_direction_t direction;  /**< Current observed rotation direction */
    float velocity_ticks_per_sec;   /**< Measured velocity in ticks per second */
    bool channel_a_state;           /**< Instantaneous logic state of Channel A (EN1) */
    bool channel_b_state;           /**< Instantaneous logic state of Channel B (EN2) */
    hal_timestamp_us_t timestamp_us;/**< Timestamp of measurement */
} encoder_state_t;

/**
 * @brief Function pointer table defining Encoder HAL interface
 */
typedef struct {
    hal_status_t (*init)(uint8_t channel, const encoder_config_t *config);
    hal_status_t (*get_state)(uint8_t channel, encoder_state_t *out_state);
    hal_status_t (*get_ticks)(uint8_t channel, int32_t *out_ticks);
    hal_status_t (*get_velocity)(uint8_t channel, float *out_velocity);
    hal_status_t (*reset_count)(uint8_t channel);
    hal_status_t (*reset_all)(void);
    hal_status_t (*deinit)(uint8_t channel);
} hal_encoder_interface_t;

/* Global driver management */
hal_status_t hal_encoder_register_driver(const hal_encoder_interface_t *driver);
hal_status_t hal_encoder_init(uint8_t channel, const encoder_config_t *config);
hal_status_t hal_encoder_get_state(uint8_t channel, encoder_state_t *out_state);
hal_status_t hal_encoder_get_ticks(uint8_t channel, int32_t *out_ticks);
hal_status_t hal_encoder_get_velocity(uint8_t channel, float *out_velocity);
hal_status_t hal_encoder_reset_count(uint8_t channel);
hal_status_t hal_encoder_reset_all(void);
hal_status_t hal_encoder_deinit(uint8_t channel);

#ifdef __cplusplus
}
#endif

#endif /* HAL_ENCODER_H */
