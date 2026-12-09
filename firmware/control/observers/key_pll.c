#include "key_pll.h"
#include "selected.h"
#include "control/generated/AtkIfControl.h"
#include "stm32f4xx.h"
#include <math.h>

/* ADC 在写 CCR 后发布连续五个区间。PendSV 做 PLL 和速度 PI。
 * PendSV 总能被 ADC 抢占，反馈帧用双缓冲一次发布。 */
typedef struct {
    ObserverSample samples[LIVE_PLL_STRIDE + 1];
    uint32_t seq, ticks;
    float field_angle, field_rpm;
} Group;
typedef struct {
    uint32_t seq;
    int mode;
    float vector_angle, omega;
} Feedback;

static Group groups[2];
static Feedback feedback[2];
static volatile unsigned feedback_index, published;
static unsigned processed, slot, index_in_group, good, bad;
static int previous_uv, previous_wv;
static bool enabled;
static LivePllState pll;
static ObserverLive stats;
static float integral;
static const float dt = 0.00025f;
#if ATK_OBSERVER_ID == 5
static float previous_rpm;
#endif

static void reset_estimator(void)
{
    pll = (LivePllState){0};
    selected_reset();
#if ATK_OBSERVER_ID == 5
    hfi_reset();
    previous_rpm=0.f;
#endif
}

void key_pll_reset(bool enable)
{
    /* 前台仅在驱动 OFF 时调用，PendSV 优先于前台。 */
    enabled = enable;
    published = processed = slot = index_in_group = good = bad = 0;
    previous_uv = previous_wv = 0;
    feedback_index = 0;
    feedback[0] = (Feedback){.mode = 1};
    reset_estimator();
    stats = (ObserverLive){.mode = 1};
    integral = 0;
    if (enable) { NVIC_SetPriority(PendSV_IRQn, 15); }
}

bool key_pll_enabled(void) { return enabled; }

void key_pll_collect(const MotorSample *s, uint32_t count, uint16_t remaining)
{
    (void)count;
    (void)remaining;
    Group *g = &groups[slot];
    ObserverSample *p = &g->samples[index_in_group];
    for (unsigned k = 0; k < 3; ++k) { p->current_ma[k] = (int16_t)(1000 * s->current_a[k]); }
    p->bus_mv = (uint16_t)(1000 * s->bus_v);
    p->u_minus_v = previous_uv;
    p->w_minus_v = previous_wv;
    previous_uv = (int)TIM1->CCR1 - (int)TIM1->CCR2;
    previous_wv = (int)TIM1->CCR3 - (int)TIM1->CCR2;
    if (++index_in_group <= LIVE_PLL_STRIDE) { return; }
    g->seq = s->sequence;
    g->ticks = TIM2->CNT;
    g->field_angle = AtkIfControl_Y.Startup_Trace[1];
    g->field_rpm = AtkIfControl_Y.Startup_Trace[0];
    slot ^= 1u;
    groups[slot].samples[0] = *p;
    index_in_group = 1;
    __DMB();
    ++published;
    SCB->ICSR = SCB_ICSR_PENDSVSET_Msk;
}

static float limit(float x, float bound)
{
    return fmaxf(-bound, fminf(bound, x));
}

void key_pll_process(void)
{
    unsigned number = published;
    if (number == processed) { return; }
    __DMB();
    Group g = groups[(number - 1u) & 1u];
    __DMB();
    bool gap = number - processed != 1 || published != number;
    processed = number;
    if (gap) {
        good = 0;
        if (stats.mode == 2 || stats.mode == 4) { stats.mode = 3; }
        reset_estimator();
        ++stats.late;
    }
    selected_step(&pll, g.samples, 1);
    LivePllState estimate = pll;
#if ATK_OBSERVER_ID == 5
    bool low_speed_lock = hfi_estimate(g.samples,g.seq,g.field_angle,g.field_rpm,&stats,&estimate);
    bool ramping=fabsf(g.field_rpm-previous_rpm)>.1f;
    previous_rpm=g.field_rpm;
    if (stats.mode == 4 && (ramping || g.field_rpm<50 || g.field_rpm>150)) { stats.mode=1; good=0; }
    if (stats.mode == 4 && !low_speed_lock) { stats.mode=3; }
    if (stats.mode == 1 && !ramping && low_speed_lock && g.field_rpm>=50 && g.field_rpm<=150) {
        stats.mode=4;
        ++stats.hfi_handoffs;
        stats.load_angle=remainderf(g.field_angle-estimate.angle,6.28318531f);
    }
#endif
    float rpm = estimate.omega * (15.0f / 3.14159265f);
    float error = g.field_rpm - rpm;
    float emf2 = pll.emf[0]*pll.emf[0] + pll.emf[1]*pll.emf[1];
    float delta = remainderf(g.field_angle - estimate.angle, 6.28318531f);
    bool credible = isfinite(rpm) && isfinite(delta) && emf2 > 1.0f &&
                    fabsf(pll.phase_error) < 0.45f && rpm > 300.0f;
    if (stats.mode == 1) {
        if (!gap && credible && g.field_rpm >= 599.0f && fabsf(error) < 75 &&
            fabsf(delta) < 0.85f) {
            if (++good >= 320) { /* 80 ms */
                stats.mode = 2;
                ++stats.handoffs;
                stats.load_angle = delta;
                integral = delta - 0.0015f*error;
                bad = 0;
            }
        } else { good = 0; }
    } else if (stats.mode == 2) {
        if (g.field_rpm <= 480) {
            stats.mode = 1;
            good = 0;
        } else {
            bad = credible && fabsf(error) < 350 ? 0 : bad + 1;
            if (bad >= 40 || !isfinite(delta) || !isfinite(rpm)) { stats.mode = 3; }
            if (!bad && stats.mode == 2) {
                float requested = 0.0015f*error + integral;
                stats.load_angle += limit(limit(requested, 0.9f) - stats.load_angle, 3.0f*dt);
                integral += dt*(0.012f*error + 12.0f*(stats.load_angle - requested));
                integral = limit(integral, 0.9f);
            }
        }
    }
    uint32_t elapsed = TIM2->CNT - g.ticks;
    if (elapsed > stats.worst_ticks) { stats.worst_ticks = elapsed; }
    if (elapsed >= 21000) { ++stats.late; }
    ++stats.updates;
    stats.rpm = rpm;
    stats.angle_rad = estimate.angle;
    unsigned next = feedback_index ^ 1u;
    /* 用带宽受限的相位伺服跟随 PLL 转子角 + 负载角。避免估角噪声直接
     * 跳变电流矢量，并给外推角速度设置随轨迹变化的边界。 */
    float trajectory = g.field_rpm * 0.20943951f;
    float trim = limit(60.0f * remainderf(stats.load_angle - delta, 6.28318531f),
                       0.12f*fabsf(trajectory));
    feedback[next] = (Feedback){g.seq, stats.mode, g.field_angle, trajectory + trim};
    __DMB();
    feedback_index = next;
}

int key_pll_angle(uint32_t seq, float *angle)
{
    const Feedback *f = &feedback[feedback_index];
    __DMB();
    if (f->mode == 1) { return 0; }
    uint32_t age = seq - f->seq;
    if ((f->mode != 2 && f->mode != 4) || age > 2u*LIVE_PLL_STRIDE) { return -1; }
    *angle = f->vector_angle + age * 0.00005f * f->omega;
    return f->mode == 4 ? 2 : 1;
}

ObserverLive key_pll_status(void) { return stats; } /* 调用者屏蔽 PendSV。 */
