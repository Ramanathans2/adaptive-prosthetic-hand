/**
 * @file mock_encoder.h
 * @brief Desktop mock adapter for 5-Channel Quadrature Encoders
 */

#ifndef MOCK_ENCODER_H
#define MOCK_ENCODER_H

#ifdef __cplusplus
extern "C" {
#endif

#include "hal/hal_encoder.h"

const hal_encoder_interface_t* mock_encoder_get_interface(void);
hal_status_t mock_encoder_set_ticks(uint8_t channel, int32_t ticks);
hal_status_t mock_encoder_add_ticks(uint8_t channel, int32_t delta_ticks);
hal_status_t mock_encoder_set_velocity(uint8_t channel, float velocity_ticks_per_sec);
hal_status_t mock_encoder_link_to_mock_motor(bool link);
void mock_encoder_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* MOCK_ENCODER_H */
