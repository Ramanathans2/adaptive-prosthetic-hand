/** @file comm_protocol.c - see comm_protocol.h */
#include "comm/comm_protocol.h"
#include <string.h>

static uint16_t crc16(const uint8_t *d, size_t n) {
    uint16_t crc = 0xFFFF;
    while (n--) {
        crc ^= (uint16_t)(*d++ << 8);
        for (int i = 0; i < 8; i++) {
            unsigned shifted = (unsigned)crc << 1;
            crc = (uint16_t)((crc & 0x8000u) ? shifted ^ 0x1021u : shifted);
        }
    }
    return crc;
}

hal_status_t comm_encode(const comm_packet_t *p, uint8_t *out, size_t capacity, size_t *out_length) {
    if (!p || !out || !out_length || p->length > COMM_MAX_PAYLOAD) return HAL_ERR_INVALID_ARG;
    size_t total = (size_t)p->length + COMM_OVERHEAD;
    if (capacity < total) return HAL_ERR_OUT_OF_RANGE;
    out[0] = 0xA5; out[1] = 0x5A;
    out[2] = p->type; out[3] = p->sequence; out[4] = p->length;
    memcpy(&out[5], p->payload, p->length);
    uint16_t crc = crc16(&out[2], 3u + p->length);
    out[total - 2] = (uint8_t)(crc >> 8);
    out[total - 1] = (uint8_t)crc;
    *out_length = total;
    return HAL_OK;
}

void comm_parser_init(comm_parser_t *c) { memset(c, 0, sizeof *c); }

/* Drop bytes until the buffer could be the beginning of a packet. */
static void resync(comm_parser_t *c, size_t skip) {
    while (skip < c->count && !(c->buffer[skip] == 0xA5 && (skip + 1 == c->count || c->buffer[skip + 1] == 0x5A))) skip++;
    c->count -= skip;
    memmove(c->buffer, c->buffer + skip, c->count);
}

bool comm_parser_push(comm_parser_t *c, uint8_t byte, comm_packet_t *out) {
    if (!c || !out) return false;
    c->buffer[c->count++] = byte;
    resync(c, 0);
    while (c->count >= 5) {
        size_t length = c->buffer[4], total = length + COMM_OVERHEAD;
        if (length > COMM_MAX_PAYLOAD) { resync(c, 1); continue; }
        if (c->count < total) return false;
        uint16_t crc = (uint16_t)((c->buffer[total - 2] << 8) | c->buffer[total - 1]);
        if (crc != crc16(&c->buffer[2], 3u + length)) { c->bad_crc++; resync(c, 1); continue; }
        out->type = c->buffer[2]; out->sequence = c->buffer[3]; out->length = (uint8_t)length;
        memcpy(out->payload, &c->buffer[5], length);
        if (c->have_sequence) c->lost += (uint8_t)(out->sequence - c->last_sequence - 1u);
        c->last_sequence = out->sequence;
        c->have_sequence = true;
        c->good++;
        resync(c, total);
        return true;
    }
    return false;
}
