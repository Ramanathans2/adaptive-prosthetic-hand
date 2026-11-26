/**
 * @file hal_comm.h
 * @brief Hardware Abstraction Layer interface for Inter-Board Communication
 * 
 * Configurable serial UART link between ESP32-CAM and NPG Lite ESP32-C6.
 */

#ifndef HAL_COMM_H
#define HAL_COMM_H

#ifdef __cplusplus
extern "C" {
#endif

#include "hal_common.h"

/**
 * @brief Communication status states
 */
typedef enum {
    COMM_STATUS_IDLE       = 0, /**< Link ready, no active transmission */
    COMM_STATUS_BUSY       = 1, /**< Transmitting or receiving */
    COMM_STATUS_TIMEOUT    = 2, /**< Response timed out */
    COMM_STATUS_CORRUPTED  = 3, /**< Framing error or bad checksum */
    COMM_STATUS_ERROR      = 4  /**< Hardware link failure */
} comm_status_t;

/**
 * @brief Communication configuration
 */
typedef struct {
    uint32_t baud_rate;          /**< Transmission baud rate (e.g. 115200) */
    uint32_t rx_timeout_ms;      /**< Receive timeout in milliseconds */
    size_t rx_buffer_size;       /**< Internal ring buffer capacity */
    size_t tx_buffer_size;       /**< Transmission buffer capacity */
} comm_config_t;

/**
 * @brief Function pointer table defining Communication HAL interface
 */
typedef struct {
    hal_status_t (*init)(const comm_config_t *config);
    hal_status_t (*send_bytes)(const uint8_t *data, size_t length, size_t *out_written);
    hal_status_t (*read_bytes)(uint8_t *buffer, size_t max_length, size_t *out_read, uint32_t timeout_ms);
    hal_status_t (*available)(size_t *out_count);
    hal_status_t (*flush)(void);
    hal_status_t (*get_status)(comm_status_t *out_status);
    hal_status_t (*deinit)(void);
} hal_comm_interface_t;

/* Global driver management */
hal_status_t hal_comm_register_driver(const hal_comm_interface_t *driver);
hal_status_t hal_comm_init(const comm_config_t *config);
hal_status_t hal_comm_send_bytes(const uint8_t *data, size_t length, size_t *out_written);
hal_status_t hal_comm_read_bytes(uint8_t *buffer, size_t max_length, size_t *out_read, uint32_t timeout_ms);
hal_status_t hal_comm_available(size_t *out_count);
hal_status_t hal_comm_flush(void);
hal_status_t hal_comm_get_status(comm_status_t *out_status);
hal_status_t hal_comm_deinit(void);

#ifdef __cplusplus
}
#endif

#endif /* HAL_COMM_H */
