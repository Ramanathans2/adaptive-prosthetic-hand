/**
 * @file  comm_protocol.h
 * @brief Packets between the camera board and the main board (MOD-13).
 *
 *   A5 5A | type | sequence | length | payload (0-16) | CRC16 high | CRC16 low
 *
 * CRC16-CCITT covers type..payload. The camera repeats its result several times a
 * second, so a damaged packet is simply dropped; no acknowledge is needed. The
 * parser finds the next packet by itself after noise or boot messages.
 */
#ifndef COMM_PROTOCOL_H
#define COMM_PROTOCOL_H

#ifdef __cplusplus
extern "C" {
#endif

#include "hal/hal_common.h"

#define COMM_MAX_PAYLOAD 16u
#define COMM_OVERHEAD    7u
#define COMM_MAX_PACKET  (COMM_MAX_PAYLOAD + COMM_OVERHEAD)

typedef enum {
    COMM_MSG_HEARTBEAT = 1,  /**< no payload: "camera board is alive"                  */
    COMM_MSG_VISION    = 2   /**< payload: class (0-3), confidence in percent (0-100)  */
} comm_msg_type_t;

typedef struct {
    uint8_t type, sequence, length;
    uint8_t payload[COMM_MAX_PAYLOAD];
} comm_packet_t;

typedef struct {
    uint8_t  buffer[COMM_MAX_PACKET];
    size_t   count;
    uint32_t good, bad_crc, lost;
    uint8_t  last_sequence;
    bool     have_sequence;
} comm_parser_t;

/** Writes a complete packet; *out_length is its size. */
hal_status_t comm_encode(const comm_packet_t *p, uint8_t *out, size_t capacity, size_t *out_length);
void comm_parser_init(comm_parser_t *c);
/** Feed one received byte. Returns true when *out holds a complete, checked packet. */
bool comm_parser_push(comm_parser_t *c, uint8_t byte, comm_packet_t *out);

#ifdef __cplusplus
}
#endif
#endif
