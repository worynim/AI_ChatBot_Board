#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "adpcm.h"
#include "walkie_config.h"

// 바이트 배치(리틀엔디언):
// [0]'W' [1]'T' [2]version [3]group [4..5]seq [6..7]predictor [8]step_index [9..]ADPCM
#define PACKET_MAGIC0 'W'
#define PACKET_MAGIC1 'T'
#define PACKET_VERSION 1
#define PACKET_HEADER_BYTES 9
#define PACKET_BYTES (PACKET_HEADER_BYTES + WALKIE_ADPCM_BYTES)  // 169

typedef struct {
    uint8_t group;           // 0..WALKIE_GROUP_COUNT-1
    uint16_t seq;
    adpcm_state_t state;     // 이 프레임 첫 샘플 직전의 인코더 상태
    const uint8_t *payload;  // WALKIE_ADPCM_BYTES 바이트. parse 시 입력 버퍼 내부를 가리킴
} voice_packet_t;

// 실패 시 0, 성공 시 PACKET_BYTES
size_t packet_build(uint8_t *buf, size_t cap, const voice_packet_t *pkt);
bool packet_parse(const uint8_t *buf, size_t len, voice_packet_t *out);

#define PACKET_MAX_GAP_FILL 4  // 이 수 이하로 빠지면 무음 프레임으로 채운다
#define PACKET_LATE_WINDOW  8  // 기대값보다 이 범위 안에서 뒤처진 seq는 늦은/중복 패킷

// 수신 seq(got)와 기대 seq(expected)를 비교한다 (65535→0 wrap 고려)
//   0: 정상이거나, 차이가 커서 새 흐름으로 보고 재동기화
//   1..PACKET_MAX_GAP_FILL: 그만큼 프레임이 빠짐
//   -1: 늦게 왔거나 중복된 패킷이므로 버림
int packet_seq_gap(uint16_t expected, uint16_t got);

// (group + 1) % WALKIE_GROUP_COUNT
uint8_t group_next(uint8_t group);
