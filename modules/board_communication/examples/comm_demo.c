/**
 * @file  comm_demo.c
 * @brief Sends and receives SYNTHETIC bytes over the simulated board-to-board UART.
 * The packet protocol (framing, CRC, retry) is not written yet; these are raw bytes.
 * Exit code 0 = every step behaved as expected.
 */
#include <stdio.h>
#include <string.h>
#include "config/system_config.h"
#include "mock/mock_comm.h"

#define EXPECT(expr, want) do { int got_ = (int)(expr); \
    printf("%-52s -> %d %s\n", #expr, got_, got_ == (int)(want) ? "(expected)" : "(UNEXPECTED)"); \
    if (got_ != (int)(want)) return 1; } while (0)

int main(void) {
    static const uint8_t PING[] = { 'P', 'I', 'N', 'G' };
    static const uint8_t PONG[] = { 'P', 'O', 'N', 'G' };
    system_config_t cfg;
    uint8_t buf[16] = { 0 };
    size_t n = 0;

    EXPECT(system_config_get_default(&cfg), HAL_OK);
    EXPECT(hal_comm_register_driver(mock_comm_get_interface()), HAL_OK);
    EXPECT(hal_comm_init(&cfg.comm), HAL_OK);

    printf("\nmain board -> camera board\n");
    EXPECT(hal_comm_send_bytes(PING, sizeof PING, &n), HAL_OK);
    mock_comm_get_tx_bytes(buf, sizeof buf, &n);
    printf("on the wire: %.*s (%lu bytes)\n", (int)n, (const char *)buf, (unsigned long)n);
    if (n != sizeof PING || memcmp(buf, PING, n) != 0) return 1;

    printf("\ncamera board -> main board\n");
    mock_comm_inject_rx_bytes(PONG, sizeof PONG);
    EXPECT(hal_comm_read_bytes(buf, sizeof buf, &n, 100), HAL_OK);
    printf("received: %.*s (%lu bytes)\n", (int)n, (const char *)buf, (unsigned long)n);
    if (n != sizeof PONG || memcmp(buf, PONG, n) != 0) return 1;

    printf("\nLink faults\n");
    EXPECT(hal_comm_read_bytes(buf, sizeof buf, &n, 100), HAL_ERR_TIMEOUT);
    mock_comm_simulate_corruption(true);
    EXPECT(hal_comm_send_bytes(PING, sizeof PING, &n), HAL_OK);
    mock_comm_get_tx_bytes(buf, sizeof buf, &n);
    printf("first byte sent 0x%02X, on the wire 0x%02X (corrupted)\n", PING[0], buf[0]);
    if (buf[0] == PING[0]) return 1;
    EXPECT(hal_comm_deinit(), HAL_OK);
    printf("DEMO RESULT: OK\n");
    return 0;
}
