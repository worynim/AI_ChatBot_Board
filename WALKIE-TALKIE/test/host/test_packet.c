#include <math.h>
#include <string.h>

#include "check.h"
#include "packet.h"

static uint8_t payload[WALKIE_ADPCM_BYTES];

static size_t build_sample(uint8_t *buf, uint8_t group, uint16_t seq)
{
    for (int i = 0; i < WALKIE_ADPCM_BYTES; i++) payload[i] = (uint8_t)i;
    voice_packet_t p = {.group = group, .seq = seq, .state = {-1200, 40}, .payload = payload};
    return packet_build(buf, PACKET_BYTES, &p);
}

static void test_build_parse_roundtrip(void)
{
    uint8_t buf[PACKET_BYTES];
    voice_packet_t out;
    CHECK(build_sample(buf, 5, 1234) == 169);
    CHECK(packet_parse(buf, sizeof(buf), &out));
    CHECK(out.group == 5);
    CHECK(out.seq == 1234);
    CHECK(out.state.predictor == -1200);
    CHECK(out.state.step_index == 40);
    CHECK(memcmp(out.payload, payload, WALKIE_ADPCM_BYTES) == 0);
}

static void test_build_rejects_small_buffer(void)
{
    uint8_t buf[PACKET_BYTES];
    voice_packet_t p = {.group = 0, .payload = payload};
    CHECK(packet_build(buf, PACKET_BYTES - 1, &p) == 0);
}

static void test_parse_rejects(void)
{
    uint8_t buf[PACKET_BYTES + 1];
    voice_packet_t out;

    build_sample(buf, 1, 1);
    buf[0] = 'X';
    CHECK(!packet_parse(buf, PACKET_BYTES, &out));  // bad magic

    build_sample(buf, 1, 1);
    buf[2] = PACKET_VERSION + 1;
    CHECK(!packet_parse(buf, PACKET_BYTES, &out));  // bad version

    build_sample(buf, 1, 1);
    CHECK(!packet_parse(buf, PACKET_BYTES - 1, &out));  // wrong length
    CHECK(!packet_parse(buf, PACKET_BYTES + 1, &out));

    build_sample(buf, 1, 1);
    buf[3] = WALKIE_GROUP_COUNT;
    CHECK(!packet_parse(buf, PACKET_BYTES, &out));  // group out of range

    build_sample(buf, 1, 1);
    buf[8] = 89;
    CHECK(!packet_parse(buf, PACKET_BYTES, &out));  // step_index out of range
}

static void test_build_rejects_group_out_of_range(void)
{
    uint8_t buf[PACKET_BYTES];
    voice_packet_t p = {.group = WALKIE_GROUP_COUNT, .payload = payload};
    CHECK(packet_build(buf, sizeof(buf), &p) == 0);
}

static void test_seq_wraps(void)
{
    uint8_t buf[PACKET_BYTES];
    voice_packet_t out;
    build_sample(buf, 0, 65535);
    CHECK(packet_parse(buf, sizeof(buf), &out));
    CHECK(out.seq == 65535);
}

static void test_packet_decodes_independently(void)
{
    int16_t pcm[3][WALKIE_FRAME_SAMPLES];
    uint8_t enc[3][WALKIE_ADPCM_BYTES];
    uint8_t pkt[3][PACKET_BYTES];
    adpcm_state_t es = {0};

    for (int f = 0; f < 3; f++) {
        for (int i = 0; i < WALKIE_FRAME_SAMPLES; i++) {
            int n = f * WALKIE_FRAME_SAMPLES + i;
            pcm[f][i] = (int16_t)(8000 * sin(2 * M_PI * 1000.0 * n / WALKIE_SAMPLE_RATE));
        }
        voice_packet_t p = {.group = 2, .seq = (uint16_t)f, .state = es, .payload = enc[f]};
        adpcm_encode(&es, pcm[f], WALKIE_FRAME_SAMPLES, enc[f]);
        CHECK(packet_build(pkt[f], PACKET_BYTES, &p) == PACKET_BYTES);
    }

    // 1→2→3 순서로 디코딩
    int16_t seq_out[WALKIE_FRAME_SAMPLES];
    adpcm_state_t ds = {0};
    for (int f = 0; f < 3; f++) {
        adpcm_decode(&ds, enc[f], WALKIE_FRAME_SAMPLES, seq_out);
    }

    // 3번째 패킷만 헤더 상태로 디코딩
    voice_packet_t out;
    int16_t solo_out[WALKIE_FRAME_SAMPLES];
    CHECK(packet_parse(pkt[2], PACKET_BYTES, &out));
    adpcm_state_t solo = out.state;
    adpcm_decode(&solo, out.payload, WALKIE_FRAME_SAMPLES, solo_out);
    CHECK(memcmp(seq_out, solo_out, sizeof(seq_out)) == 0);
}

static void test_group_next(void)
{
    CHECK(group_next(0) == 1);
    CHECK(group_next(6) == 7);
    CHECK(group_next(7) == 0);
}

static void test_seq_gap(void)
{
    CHECK(packet_seq_gap(10, 10) == 0);
    CHECK(packet_seq_gap(10, 12) == 2);
    CHECK(packet_seq_gap(10, 14) == 4);
    CHECK(packet_seq_gap(10, 15) == 0);     // 큰 점프: 재동기화
    CHECK(packet_seq_gap(10, 100) == 0);
    CHECK(packet_seq_gap(65535, 1) == 2);   // wrap
    CHECK(packet_seq_gap(0, 65535) == -1);  // wrap 너머 늦은 패킷
    CHECK(packet_seq_gap(10, 9) == -1);     // 중복/늦음
    CHECK(packet_seq_gap(10, 2) == -1);
    CHECK(packet_seq_gap(10, 1) == 0);      // 창 밖: 재동기화
}

int main(void)
{
    test_build_parse_roundtrip();
    test_build_rejects_small_buffer();
    test_build_rejects_group_out_of_range();
    test_parse_rejects();
    test_seq_wraps();
    test_packet_decodes_independently();
    test_group_next();
    test_seq_gap();
    CHECK_SUMMARY();
}
