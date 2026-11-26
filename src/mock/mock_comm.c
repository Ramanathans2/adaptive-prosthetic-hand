/**
 * @file mock_comm.c
 * @brief Desktop mock adapter implementation for Inter-Board Communication
 */

#include "mock/mock_comm.h"
#include <string.h>

#define MOCK_COMM_FIFO_CAPACITY 1024

static uint8_t s_rx_fifo[MOCK_COMM_FIFO_CAPACITY];
static size_t  s_rx_head = 0;
static size_t  s_rx_tail = 0;

static uint8_t s_tx_fifo[MOCK_COMM_FIFO_CAPACITY];
static size_t  s_tx_count = 0;

static bool s_simulate_timeout = false;
static bool s_simulate_corruption = false;
static comm_config_t s_config;

static hal_status_t mock_comm_init_impl(const comm_config_t *config) {
    if (!config) return HAL_ERR_INVALID_ARG;
    memcpy(&s_config, config, sizeof(comm_config_t));
    s_rx_head = 0;
    s_rx_tail = 0;
    s_tx_count = 0;
    s_simulate_timeout = false;
    s_simulate_corruption = false;
    return HAL_OK;
}

static hal_status_t mock_comm_send_bytes_impl(const uint8_t *data, size_t length, size_t *out_written) {
    if (!data || length == 0) return HAL_ERR_INVALID_ARG;
    if (s_simulate_timeout) return HAL_ERR_TIMEOUT;

    size_t written = 0;
    for (size_t i = 0; i < length && s_tx_count < MOCK_COMM_FIFO_CAPACITY; i++) {
        uint8_t byte = data[i];
        if (s_simulate_corruption && (i == 0)) {
            byte ^= 0xFF; /* Corrupt byte for checksum testing */
        }
        s_tx_fifo[s_tx_count++] = byte;
        written++;
    }

    if (out_written) *out_written = written;
    return HAL_OK;
}

static hal_status_t mock_comm_read_bytes_impl(uint8_t *buffer, size_t max_length, size_t *out_read, uint32_t timeout_ms) {
    if (!buffer || max_length == 0 || !out_read) return HAL_ERR_INVALID_ARG;
    (void)timeout_ms;

    if (s_simulate_timeout) {
        *out_read = 0;
        return HAL_ERR_TIMEOUT;
    }

    size_t count = 0;
    while (s_rx_tail != s_rx_head && count < max_length) {
        buffer[count++] = s_rx_fifo[s_rx_tail];
        s_rx_tail = (s_rx_tail + 1) % MOCK_COMM_FIFO_CAPACITY;
    }

    *out_read = count;
    if (count == 0) return HAL_ERR_TIMEOUT;
    return HAL_OK;
}

static hal_status_t mock_comm_available_impl(size_t *out_count) {
    if (!out_count) return HAL_ERR_INVALID_ARG;
    if (s_rx_head >= s_rx_tail) {
        *out_count = s_rx_head - s_rx_tail;
    } else {
        *out_count = (MOCK_COMM_FIFO_CAPACITY - s_rx_tail) + s_rx_head;
    }
    return HAL_OK;
}

static hal_status_t mock_comm_flush_impl(void) {
    s_rx_head = 0;
    s_rx_tail = 0;
    s_tx_count = 0;
    return HAL_OK;
}

static hal_status_t mock_comm_get_status_impl(comm_status_t *out_status) {
    if (!out_status) return HAL_ERR_INVALID_ARG;
    if (s_simulate_timeout) {
        *out_status = COMM_STATUS_TIMEOUT;
    } else if (s_simulate_corruption) {
        *out_status = COMM_STATUS_CORRUPTED;
    } else {
        *out_status = COMM_STATUS_IDLE;
    }
    return HAL_OK;
}

static hal_status_t mock_comm_deinit_impl(void) {
    s_rx_head = 0;
    s_rx_tail = 0;
    s_tx_count = 0;
    return HAL_OK;
}

static const hal_comm_interface_t s_mock_comm_driver = {
    .init        = mock_comm_init_impl,
    .send_bytes  = mock_comm_send_bytes_impl,
    .read_bytes  = mock_comm_read_bytes_impl,
    .available   = mock_comm_available_impl,
    .flush       = mock_comm_flush_impl,
    .get_status  = mock_comm_get_status_impl,
    .deinit      = mock_comm_deinit_impl
};

const hal_comm_interface_t* mock_comm_get_interface(void) {
    return &s_mock_comm_driver;
}

hal_status_t mock_comm_inject_rx_bytes(const uint8_t *data, size_t length) {
    if (!data || length == 0) return HAL_ERR_INVALID_ARG;
    for (size_t i = 0; i < length; i++) {
        size_t next_head = (s_rx_head + 1) % MOCK_COMM_FIFO_CAPACITY;
        if (next_head == s_rx_tail) break; /* Buffer full */
        s_rx_fifo[s_rx_head] = data[i];
        s_rx_head = next_head;
    }
    return HAL_OK;
}

hal_status_t mock_comm_get_tx_bytes(uint8_t *buffer, size_t max_length, size_t *out_read) {
    if (!buffer || max_length == 0 || !out_read) return HAL_ERR_INVALID_ARG;
    size_t to_copy = (s_tx_count < max_length) ? s_tx_count : max_length;
    memcpy(buffer, s_tx_fifo, to_copy);
    *out_read = to_copy;
    if (to_copy < s_tx_count) {
        memmove(s_tx_fifo, s_tx_fifo + to_copy, s_tx_count - to_copy);
        s_tx_count -= to_copy;
    } else {
        s_tx_count = 0;
    }
    return HAL_OK;
}

hal_status_t mock_comm_simulate_timeout(bool enable) {
    s_simulate_timeout = enable;
    return HAL_OK;
}

hal_status_t mock_comm_simulate_corruption(bool enable) {
    s_simulate_corruption = enable;
    return HAL_OK;
}

void mock_comm_reset(void) {
    s_rx_head = 0;
    s_rx_tail = 0;
    s_tx_count = 0;
    s_simulate_timeout = false;
    s_simulate_corruption = false;
}
