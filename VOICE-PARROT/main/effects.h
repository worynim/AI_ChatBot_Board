#pragma once

#include <stddef.h>
#include <stdint.h>

// 재생할 때 입히는 음성 효과. 녹음 원본은 바꾸지 않는다
typedef enum {
    EFFECT_NORMAL,    // 그대로
    EFFECT_CHIPMUNK,  // 1.6배 빠르게 (높고 빠른 목소리)
    EFFECT_MONSTER,   // 0.7배 느리게 (낮고 느린 목소리)
    EFFECT_ROBOT,     // 채널 보코더: 고정 음높이 반송파로 다시 합성한 로봇 목소리
    EFFECT_REVERSE,   // 끝에서부터 거꾸로
    EFFECT_ECHO,      // 250ms 메아리, 피드백 0.5, 끝난 뒤 1초 여운
    EFFECT_8BIT,      // 4kHz로 낮추고 5비트로 깎은 옛날 게임기 소리
    EFFECT_ALIEN,     // 7Hz로 떨리는 목소리 (비브라토 ±1.5반음)
    EFFECT_CHORUS,    // 조금씩 늦고 흔들리는 두 목소리를 겹친 합창
    EFFECT_COUNT
} effect_t;

#define EFFECT_ECHO_DELAY   4000   // 250ms @16kHz
#define EFFECT_ECHO_TAIL    16000  // 소리가 끝난 뒤 메아리 여운 1초
#define EFFECT_ROBOT_BANDS      16   // 보코더 대역 수 (150Hz~6kHz 로그 간격)
#define EFFECT_ROBOT_CARRIER_HZ 110  // 로봇 목소리의 고정 음높이
#define EFFECT_CHORUS_TAIL      528  // 가장 늦은 목소리(30ms + 3ms)가 끝날 때까지 더 내는 샘플 수

// 원본 샘플 i(start <= i < end)를 돌려준다. 증폭과 페이드는 호출 쪽에서 처리한다
typedef int16_t (*effect_source_fn)(void *ctx, size_t i);

typedef struct {
    int32_t x1, x2, y1, y2;
} effect_biquad_t;

typedef struct {
    effect_biquad_t ana[EFFECT_ROBOT_BANDS];  // 목소리 분석 필터
    effect_biquad_t syn[EFFECT_ROBOT_BANDS];  // 반송파 합성 필터 (계수는 같다)
    int32_t env[EFFECT_ROBOT_BANDS];          // 대역별 목소리 크기
    uint32_t noise;                           // 잡음 반송파 난수 상태
} effect_robot_t;

typedef struct {
    effect_t effect;
    size_t start, end;
    size_t idx;        // 다음에 읽을 원본 위치 (REVERSE는 다음에 읽을 위치 + 1)
    uint32_t frac;     // 리샘플 소수부 (Q16)
    uint32_t phase;    // ROBOT 반송파 / ALIEN·CHORUS 흔들림 위상 (Q32, 한 바퀴 = 2^32)
    uint32_t phase2;   // CHORUS 두 번째 목소리 흔들림 위상
    int16_t held;      // 8BIT: 붙잡고 있는 샘플
    size_t tail;       // ECHO: 원본이 끝난 뒤 낸 샘플 수
    size_t delay_pos;
    union {
        int16_t delay[EFFECT_ECHO_DELAY];  // ECHO 지연선 (8KB)
        effect_robot_t robot;
    } u;
} effect_state_t;

const char *effect_name(effect_t e);

// ROBOT 필터 계수와 반송파 이득을 미리 구한다 (약 70ms). 부르지 않으면 첫 ROBOT 재생 때 구한다
void effect_init(void);

void effect_start(effect_state_t *st, effect_t e, size_t start, size_t end);

// 최대 n개를 out에 만든다. 끝에 닿았을 때만 n보다 적게, 다 끝나면 0을 돌려준다
size_t effect_render(effect_state_t *st, effect_source_fn src, void *ctx, int16_t *out, size_t n);

// 지금 재생 중인 원본 위치 (화면 커서용). 항상 [start, end] 안
size_t effect_source_pos(const effect_state_t *st);
