#include "packet.h"

#include <string.h>

size_t packet_build(uint8_t *buf, size_t cap, const voice_packet_t *pkt)
{
    if (cap < PACKET_BYTES || pkt->group >= WALKIE_GROUP_COUNT) {
        return 0;
    }
    uint16_t pred = (uint16_t)pkt->state.predictor;
    buf[0] = PACKET_MAGIC0;
    buf[1] = PACKET_MAGIC1;
    buf[2] = PACKET_VERSION;
    buf[3] = pkt->group;
    buf[4] = (uint8_t)(pkt->seq & 0xFF);
    buf[5] = (uint8_t)(pkt->seq >> 8);
    buf[6] = (uint8_t)(pred & 0xFF);
    buf[7] = (uint8_t)(pred >> 8);
    buf[8] = pkt->state.step_index;
    memcpy(buf + PACKET_HEADER_BYTES, pkt->payload, WALKIE_ADPCM_BYTES);
    return PACKET_BYTES;
}

bool packet_parse(const uint8_t *buf, size_t len, voice_packet_t *out)
{
    if (len != PACKET_BYTES || buf[0] != PACKET_MAGIC0 || buf[1] != PACKET_MAGIC1 ||
        buf[2] != PACKET_VERSION || buf[3] >= WALKIE_GROUP_COUNT || buf[8] > 88) {
        return false;
    }
    out->group = buf[3];
    out->seq = (uint16_t)(buf[4] | (buf[5] << 8));
    out->state.predictor = (int16_t)(uint16_t)(buf[6] | (buf[7] << 8));
    out->state.step_index = buf[8];
    out->payload = buf + PACKET_HEADER_BYTES;
    return true;
}

int packet_seq_gap(uint16_t expected, uint16_t got)
{
    uint16_t d = (uint16_t)(got - expected);
    if (d >= (uint16_t)(0x10000 - PACKET_LATE_WINDOW)) {
        return -1;
    }
    return d <= PACKET_MAX_GAP_FILL ? d : 0;
}

uint8_t group_next(uint8_t group)
{
    return (uint8_t)((group + 1) % WALKIE_GROUP_COUNT);
}
