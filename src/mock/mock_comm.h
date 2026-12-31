/**
 * @file mock_comm.h
 * @brief Desktop mock adapter for Inter-Board Communication
 */

#ifndef MOCK_COMM_H
#define MOCK_COMM_H

#ifdef __cplusplus
extern "C" {
#endif

#include "hal/hal_comm.h"

const hal_comm_interface_t* mock_comm_get_interface(void);
hal_status_t mock_comm_inject_rx_bytes(const uint8_t *data, size_t length);
hal_status_t mock_comm_get_tx_bytes(uint8_t *buffer, size_t max_length, size_t *out_read);
hal_status_t mock_comm_simulate_timeout(bool enable);
hal_status_t mock_comm_simulate_corruption(bool enable);
void mock_comm_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* MOCK_COMM_H */
