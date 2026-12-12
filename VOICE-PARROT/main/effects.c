#include "effects.h"

#include <math.h>
#include <stdbool.h>
#include <string.h>

#define STEP_CHIPMUNK_Q16 104858  // 1.6 * 65536
#define STEP_MONSTER_Q16  45875   // 0.7 * 65536

// ROBOT 채널 보코더: 목소리를 대역별로 나눠 크기만 재고, 고정 음높이 톱니파(자음용 위쪽 대역은 잡음)를
// 같은 대역 필터로 걸러 그 크기대로 다시 합친다. 억양이 사라지고 한 음으로 말하는 로봇 목소리가 된다.
// 말을 알아듣기 쉽게 원음을 30% 섞는다
#define ROBOT_LOW_HZ        150.0f
#define ROBOT_HIGH_HZ       6000.0f
#define ROBOT_Q             4.0f
#define ROBOT_NOISE_HZ      3000.0f  // 이보다 높은 대역(위쪽 3개)은 잡음 반송파 (ㅅ·ㅊ·ㅌ 같은 자음을 살린다)
#define ROBOT_IN_SHIFT      4        // 필터 정밀도를 위해 16배로 키워 계산한다
#define ROBOT_ATTACK_Q15    1024     // 크기 따라가기: 커질 때 약 2ms (32768 / (16000 * 0.002))
#define ROBOT_RELEASE_Q15   171      // 작아질 때 약 12ms
#define ROBOT_CARRIER_LEVEL 4096     // 대역 반송파를 평균 |값| 4096(=1.0, Q12)으로 맞춘다
#define ROBOT_WET_Q8        179      // 보코더 70%
#define ROBOT_DRY_Q8        77       // 원음 30%
#define ROBOT_VOC_GAIN_Q8   128      // 보코더 출력 이득 0.5: 원음과 비슷한 크기. 톱니파 봉우리가 약 1.4% 잘린다 (호스트에서 모음 비슷한 소리로 맞춘 값)
#define ROBOT_COEF_SHIFT    29       // 필터 계수 Q29
#define ROBOT_PHASE_STEP    ((uint32_t)(4294967296.0 * EFFECT_ROBOT_CARRIER_HZ / 16000))

// 8BIT: 4샘플마다 한 번만 읽고(4kHz) 위 5비트만 남긴다
#define BIT8_HOLD 4
#define BIT8_BITS 5

// ALIEN: 7Hz로 읽는 위치를 ±32샘플(2ms) 흔든다. 음높이 변화 최대 2π·7·32/16000 ≈ 8.8% ≈ ±1.5반음
#define ALIEN_LFO_STEP ((uint32_t)(4294967296.0 * 7 / 16000))
#define ALIEN_DEPTH    32

// CHORUS: 원음 + 20ms, 30ms 늦은 두 목소리. 각각 0.8Hz, 1.1Hz로 ±3ms 흔든다
#define CHORUS_DELAY1  320
#define CHORUS_DELAY2  480
#define CHORUS_DEPTH   48
#define CHORUS_STEP1   ((uint32_t)(4294967296.0 * 0.8 / 16000))
#define CHORUS_STEP2   ((uint32_t)(4294967296.0 * 1.1 / 16000))
#define CHORUS_MIX_Q8  115  // 세 목소리 합에 0.45를 곱한다

// 사인 한 주기 64칸 (Q15). 칸 사이는 선형 보간한다
static const int16_t SINE64[64] = {
    0, 3212, 6393, 9512, 12539, 15446, 18204, 20787, 23170, 25329, 27245, 28898, 30273,
    31356, 32137, 32609, 32767, 32609, 32137, 31356, 30273, 28898, 27245, 25329, 23170,
    20787, 18204, 15446, 12539, 9512, 6393, 3212, 0, -3212, -6393, -9512, -12539, -15446,
    -18204, -20787, -23170, -25329, -27245, -28898, -30273, -31356, -32137, -32609, -32767,
    -32609, -32137, -31356, -30273, -28898, -27245, -25329, -23170, -20787, -18204, -15446,
    -12539, -9512, -6393, -3212,
};

typedef struct {
    int32_t b0, a1, a2;  // 대역통과: b1 = 0, b2 = -b0
} robot_coef_t;

static robot_coef_t robot_coef[EFFECT_ROBOT_BANDS];
static int32_t robot_carrier_gain_q16[EFFECT_ROBOT_BANDS];
static bool robot_noise_band[EFFECT_ROBOT_BANDS];
static bool robot_ready;

static int16_t sat16(int32_t v)
{
    if (v > INT16_MAX) return INT16_MAX;
    if (v < INT16_MIN) return INT16_MIN;
    return (int16_t)v;
}

const char *effect_name(effect_t e)
{
    static const char *NAMES[EFFECT_COUNT] = {
        [EFFECT_NORMAL] = "NORMAL",   [EFFECT_CHIPMUNK] = "CHIPMUNK", [EFFECT_MONSTER] = "MONSTER",
        [EFFECT_ROBOT] = "ROBOT",     [EFFECT_REVERSE] = "REVERSE",   [EFFECT_ECHO] = "ECHO",
        [EFFECT_8BIT] = "8BIT",       [EFFECT_ALIEN] = "ALIEN",       [EFFECT_CHORUS] = "CHORUS",
    };
    return (unsigned)e < EFFECT_COUNT ? NAMES[e] : "?";
}

static int32_t biquad(effect_biquad_t *f, const robot_coef_t *c, int32_t x)
{
    int64_t acc = (int64_t)c->b0 * (x - f->x2) - (int64_t)c->a1 * f->y1 - (int64_t)c->a2 * f->y2;
    int32_t y = (int32_t)(acc >> ROBOT_COEF_SHIFT);
    f->x2 = f->x1;
    f->x1 = x;
    f->y2 = f->y1;
    f->y1 = y;
    return y;
}

static int32_t robot_saw(uint32_t *phase)
{
    *phase += ROBOT_PHASE_STEP;
    return ((int32_t)(*phase >> 16) - 32768) << ROBOT_IN_SHIFT;  // 배음이 풍부한 톱니파
}

static int32_t robot_noise(uint32_t *x)
{
    *x ^= *x << 13;  // xorshift32
    *x ^= *x >> 17;
    *x ^= *x << 5;
    return ((int32_t)(*x >> 16) - 32768) << ROBOT_IN_SHIFT;
}

// 처음 한 번: 필터 계수를 구하고, 대역마다 반송파를 실제로 걸러 평균 크기를 재서 이득을 맞춘다
void effect_init(void)
{
    for (int b = 0; b < EFFECT_ROBOT_BANDS; b++) {
        float fc = ROBOT_LOW_HZ * powf(ROBOT_HIGH_HZ / ROBOT_LOW_HZ, (float)b / (EFFECT_ROBOT_BANDS - 1));
        robot_noise_band[b] = fc > ROBOT_NOISE_HZ;
        float w = 2.0f * (float)M_PI * fc / 16000.0f;
        float alpha = sinf(w) / (2.0f * ROBOT_Q);
        float a0 = 1.0f + alpha, scale = (float)(1 << ROBOT_COEF_SHIFT);
        robot_coef[b].b0 = (int32_t)(alpha / a0 * scale);
        robot_coef[b].a1 = (int32_t)(-2.0f * cosf(w) / a0 * scale);
        robot_coef[b].a2 = (int32_t)((1.0f - alpha) / a0 * scale);

        effect_biquad_t f = {0};
        uint32_t phase = 0, noise = 1;
        int64_t sum = 0;
        for (int i = 0; i < 9600; i++) {  // 앞 3200개는 필터가 자리 잡는 시간
            int32_t c = robot_noise_band[b] ? robot_noise(&noise) : robot_saw(&phase);
            int32_t y = biquad(&f, &robot_coef[b], c);
            if (i >= 3200) sum += y < 0 ? -y : y;
        }
        int64_t mean = sum / 6400;
        robot_carrier_gain_q16[b] = mean > 0 ? (int32_t)(((int64_t)ROBOT_CARRIER_LEVEL << 16) / mean) : 0;
    }
    robot_ready = true;
}

static int16_t robot_sample(effect_state_t *st, int16_t in)
{
    effect_robot_t *r = &st->u.robot;
    int32_t x = (int32_t)in << ROBOT_IN_SHIFT;
    int32_t saw = robot_saw(&st->phase);
    int32_t noise = robot_noise(&r->noise);
    int64_t sum = 0;
    for (int b = 0; b < EFFECT_ROBOT_BANDS; b++) {
        int32_t a = biquad(&r->ana[b], &robot_coef[b], x);
        int32_t m = a < 0 ? -a : a;
        int32_t k = m > r->env[b] ? ROBOT_ATTACK_Q15 : ROBOT_RELEASE_Q15;
        r->env[b] += (int32_t)(((int64_t)(m - r->env[b]) * k) >> 15);
        int32_t c = biquad(&r->syn[b], &robot_coef[b], robot_noise_band[b] ? noise : saw);
        int32_t cn = (int32_t)(((int64_t)c * robot_carrier_gain_q16[b]) >> 16);  // 평균 |값| 4096
        sum += (int64_t)cn * r->env[b];
    }
    int64_t voc = ((sum >> (12 + ROBOT_IN_SHIFT)) * ROBOT_VOC_GAIN_Q8) >> 8;
    int64_t y = (voc * ROBOT_WET_Q8 + (int64_t)in * ROBOT_DRY_Q8) >> 8;
    return sat16(y > INT16_MAX ? INT16_MAX : y < INT16_MIN ? INT16_MIN : (int32_t)y);
}

void effect_start(effect_state_t *st, effect_t e, size_t start, size_t end)
{
    st->effect = e;
    st->start = start;
    st->end = end < start ? start : end;
    st->idx = e == EFFECT_REVERSE ? st->end : start;
    st->frac = 0;
    st->phase = 0;
    st->phase2 = 0;
    st->held = 0;
    st->tail = 0;
    st->delay_pos = 0;
    if (e == EFFECT_ECHO) {
        memset(st->u.delay, 0, sizeof(st->u.delay));
    }
    if (e == EFFECT_ROBOT) {
        if (!robot_ready) effect_init();
        memset(&st->u.robot, 0, sizeof(st->u.robot));
        st->u.robot.noise = 1;
    }
}

static int32_t lfo_sine(uint32_t phase)
{
    uint32_t k = phase >> 26;                       // 64칸 중 몇 번째
    int32_t f = (int32_t)((phase >> 10) & 0xFFFF);  // 칸 안의 위치 (Q16)
    int32_t a = SINE64[k], b = SINE64[(k + 1) & 63];
    return a + (((b - a) * f) >> 16);
}

// start 기준 위치 p(Q16)의 원본을 선형 보간해 읽는다. 원본 범위 밖은 무음
static int32_t read_at(const effect_state_t *st, effect_source_fn src, void *ctx, int64_t p_q16)
{
    if (p_q16 < 0) return 0;
    size_t i = st->start + (size_t)(p_q16 >> 16);
    if (i >= st->end) return 0;
    int32_t frac = (int32_t)(p_q16 & 0xFFFF);
    int32_t s0 = src(ctx, i);
    int32_t s1 = i + 1 < st->end ? src(ctx, i + 1) : s0;
    return s0 + (int32_t)(((int64_t)(s1 - s0) * frac) >> 16);
}

// 지금 출력 위치에서 delay + depth*sin(위상)만큼 앞의 원본 (지연, depth는 샘플 단위)
static int32_t read_delayed(const effect_state_t *st, effect_source_fn src, void *ctx, int delay, int depth,
                            uint32_t phase)
{
    int64_t p = ((int64_t)(st->idx - st->start) << 16) - ((int64_t)delay << 16) - (int64_t)depth * lfo_sine(phase) * 2;
    return read_at(st, src, ctx, p);
}

// 선형 보간으로 원본을 step 간격으로 읽는다
static size_t render_resample(effect_state_t *st, uint32_t step, effect_source_fn src, void *ctx,
                              int16_t *out, size_t n)
{
    size_t k = 0;
    while (k < n && st->idx < st->end) {
        int32_t s0 = src(ctx, st->idx);
        int32_t s1 = st->idx + 1 < st->end ? src(ctx, st->idx + 1) : s0;
        out[k++] = (int16_t)(s0 + (int32_t)(((int64_t)(s1 - s0) * st->frac) >> 16));
        st->frac += step;
        st->idx += st->frac >> 16;
        st->frac &= 0xFFFF;
    }
    return k;
}

// 피드백 메아리: y[i] = x[i] + 0.5 * y[i - 지연]. 원본이 끝나면 x = 0으로 여운을 낸다
static size_t render_echo(effect_state_t *st, effect_source_fn src, void *ctx, int16_t *out, size_t n)
{
    size_t k = 0;
    while (k < n) {
        int32_t x;
        if (st->idx < st->end) {
            x = src(ctx, st->idx++);
        } else if (st->tail < EFFECT_ECHO_TAIL) {
            x = 0;
            st->tail++;
        } else {
            break;
        }
        int16_t y = sat16(x + st->u.delay[st->delay_pos] / 2);
        st->u.delay[st->delay_pos] = y;
        st->delay_pos = (st->delay_pos + 1) % EFFECT_ECHO_DELAY;
        out[k++] = y;
    }
    return k;
}

size_t effect_render(effect_state_t *st, effect_source_fn src, void *ctx, int16_t *out, size_t n)
{
    size_t k = 0;
    switch (st->effect) {
    case EFFECT_CHIPMUNK:
        return render_resample(st, STEP_CHIPMUNK_Q16, src, ctx, out, n);
    case EFFECT_MONSTER:
        return render_resample(st, STEP_MONSTER_Q16, src, ctx, out, n);
    case EFFECT_ECHO:
        return render_echo(st, src, ctx, out, n);
    case EFFECT_REVERSE:
        while (k < n && st->idx > st->start) {
            out[k++] = src(ctx, --st->idx);
        }
        return k;
    case EFFECT_ROBOT:
        while (k < n && st->idx < st->end) {
            out[k++] = robot_sample(st, src(ctx, st->idx++));
        }
        return k;
    case EFFECT_8BIT:
        while (k < n && st->idx < st->end) {
            if ((st->idx - st->start) % BIT8_HOLD == 0) {
                st->held = (int16_t)((src(ctx, st->idx) >> (16 - BIT8_BITS)) * (1 << (16 - BIT8_BITS)));
            }
            out[k++] = st->held;
            st->idx++;
        }
        return k;
    case EFFECT_ALIEN:
        // 늦춤 depth*(1 + sin)은 0..2*depth라서 앞을 읽는 일이 없다. 녹음 끝의 최대 4ms는 들리지 않는다
        while (k < n && st->idx < st->end) {
            out[k++] = sat16(read_delayed(st, src, ctx, ALIEN_DEPTH, ALIEN_DEPTH, st->phase));
            st->phase += ALIEN_LFO_STEP;
            st->idx++;
        }
        return k;
    case EFFECT_CHORUS:
        while (k < n && st->idx < st->end + EFFECT_CHORUS_TAIL) {
            int32_t dry = st->idx < st->end ? src(ctx, st->idx) : 0;
            int32_t v1 = read_delayed(st, src, ctx, CHORUS_DELAY1, CHORUS_DEPTH, st->phase);
            int32_t v2 = read_delayed(st, src, ctx, CHORUS_DELAY2, CHORUS_DEPTH, st->phase2);
            out[k++] = sat16(((dry + v1 + v2) * CHORUS_MIX_Q8) >> 8);
            st->phase += CHORUS_STEP1;
            st->phase2 += CHORUS_STEP2;
            st->idx++;
        }
        return k;
    default:  // EFFECT_NORMAL
        while (k < n && st->idx < st->end) {
            out[k++] = src(ctx, st->idx++);
        }
        return k;
    }
}

size_t effect_source_pos(const effect_state_t *st)
{
    return st->idx > st->end ? st->end : st->idx;
}
