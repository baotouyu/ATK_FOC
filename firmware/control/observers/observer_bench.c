#include "observer_bench.h"
#include "live_pll.h"
#include "key_pll.h"
#include "generated/observer_step.h"
#include "generated/hfi_axis.h"
#include "control/if_control.h"
#include "stm32f4xx.h"
#include <math.h>

enum { SAMPLES = 4096, COAST_SAMPLES = 160, COAST_STRIDE = 20, TEST_FRAMES = 3600 };
static const float pi = 3.14159265f;
static ObserverSample capture[SAMPLES];
static CoastSample coast[COAST_SAMPLES];
static volatile unsigned used;
static volatile unsigned coast_used;
static unsigned first_commit;
static uint32_t first_sequence;
static int capture_rpm;
static int previous_uv, previous_wv;
static LivePllState live_state;
static volatile ObserverLive live_stats;
static uint32_t group_ready_ticks[(SAMPLES-1)/LIVE_PLL_STRIDE];
static unsigned processed;

/* 优先级低于 ADC、TIM1 和串口。读已经提交到 RAM 的完整分组。 */
void PendSV_Handler(void)
{
    if (key_pll_enabled()) { key_pll_process(); return; }
    unsigned count = used;
    __DMB();
    while (processed + LIVE_PLL_STRIDE < count) {
        live_pll_step(&live_state,&capture[processed],capture_rpm>0 ? 1 : -1);
        processed += LIVE_PLL_STRIDE;
        uint32_t elapsed = TIM2->CNT - group_ready_ticks[processed/LIVE_PLL_STRIDE-1];
        if (elapsed > live_stats.worst_ticks) { live_stats.worst_ticks=elapsed; }
        if (elapsed >= LIVE_PLL_STRIDE*4200u) { ++live_stats.late; }
        ++live_stats.updates;
        live_stats.rpm=live_state.omega*(15.0f/pi);
        live_stats.angle_rad=live_state.angle;
    }
}

ObserverLive observer_live_status(void)
{
    /* 仅屏蔽 PendSV 等低优先级异常，ADC、TIM1 保持可抢占。 */
    uint32_t previous=__get_BASEPRI();
    __set_BASEPRI_MAX(15u << (8u-__NVIC_PRIO_BITS));
    __DSB();
    __ISB();
    ObserverLive result=key_pll_enabled() ? key_pll_status() : live_stats;
    __set_BASEPRI(previous);
    return result;
}

static void collect(const MotorSample *s, uint32_t commit, uint16_t remaining)
{
    (void)remaining;
    if (commit >= first_commit + SAMPLES) { return; }
    if (commit >= first_commit) {
        if (commit == first_commit) { first_sequence = s->sequence; }
        ObserverSample *p = &capture[commit - first_commit];
        for (unsigned k=0; k<3; ++k) { p->current_ma[k]=(int16_t)(s->current_a[k]*1000.0f); }
        p->bus_mv=(uint16_t)(s->bus_v*1000.0f);
        p->u_minus_v=(int16_t)previous_uv;
        p->w_minus_v=(int16_t)previous_wv;
        unsigned index=commit-first_commit;
        __DMB();
        used=index+1u;
        if (index && index%LIVE_PLL_STRIDE==0) {
            group_ready_ticks[index/LIVE_PLL_STRIDE-1] = TIM2->CNT;
            SCB->ICSR=SCB_ICSR_PENDSVSET_Msk;
        }
    }
    /* 此刻预装载寄存器刚写完，新值在下一谷值生效。 */
    previous_uv=(int)TIM1->CCR1-(int)TIM1->CCR2;
    previous_wv=(int)TIM1->CCR3-(int)TIM1->CCR2;
}

static bool collect_coast(const MotorSample *s)
{
    unsigned n = coast_used;
    if (n && s->sequence - coast[n-1].sequence < COAST_STRIDE) { return true; }
    coast[n].sequence = s->sequence;
    for (unsigned phase=0; phase<3; ++phase) { coast[n].phase_v[phase] = s->phase_ground_v[phase]; }
    coast_used = n+1;
    return coast_used < COAST_SAMPLES;
}

bool observer_capture_start(int rpm, const MotorLimits *limits)
{
    bool mid_speed = rpm == 600 || rpm == -600;
    if (!motor_is_off() || (!mid_speed && rpm != 60 && rpm != -60)) { return false; }
    if (!if_control_capture_jog((float)rpm,limits,mid_speed ? 900 : 500,collect)) { return false; }
    first_commit = mid_speed ? 13801u : 3501u;
    capture_rpm=rpm;
    NVIC_SetPriority(PendSV_IRQn,15);
    processed=0;
    live_state=(LivePllState){0};
    live_stats=(ObserverLive){0};
    used=0;
    coast_used=0;
    first_sequence=0;
    if (mid_speed) { motor_watch_off_samples(collect_coast); }
    return true;
}

ObserverCapture observer_capture_data(void)
{
    return (ObserverCapture){capture,coast,used,coast_used,first_sequence,capture_rpm};
}

static void step(unsigned kind, int direction, const float v[2], const float i[2],
                 ObserverResult *r, float y[2], uint64_t *total)
{
    uint32_t begin=TIM2->CNT;
    observer_step((uint8_t)kind,r->frames==0,v,i,(float)direction,y);
    uint32_t ticks=TIM2->CNT-begin;
    if (ticks>r->peak_ticks) { r->peak_ticks=ticks; }
    *total+=ticks;
    ++r->frames;
}

static void finish(ObserverResult *r, float y[2], uint64_t total)
{
    r->average_ticks=(uint32_t)(total/r->frames);
    if (isfinite(y[0]) && isfinite(y[1])) {
        r->angle_mdeg=(int32_t)(y[0]*180000.0f/pi);
        r->rpm=(int32_t)lroundf(y[1]*15.0f/pi);
        r->pass=true;
    }
}

ObserverResult observer_replay(unsigned kind)
{
    ObserverResult r={0};
    if (!motor_is_off() || !used || kind<1 || kind>4) { return r; }
    uint64_t total=0;
    float y[2]={0};
    for (unsigned k=0;k<used;++k) {
        const ObserverSample *p=&capture[k];
        float scale=p->bus_mv/(1000.0f*(float)TIM1->ARR);
        float v[2]={(2*p->u_minus_v-p->w_minus_v)*scale/3.0f,-p->w_minus_v*scale*0.57735027f};
        float i[2]={(2*p->current_ma[0]-p->current_ma[1]-p->current_ma[2])/3000.0f,
                    (p->current_ma[1]-p->current_ma[2])*0.00057735027f};
        step(kind,capture_rpm > 0 ? 1 : -1,v,i,&r,y,&total);
    }
    finish(&r,y,total);
    return r;
}

ObserverResult observer_selftest(unsigned kind, int direction)
{
    ObserverResult r={0};
    if (!motor_is_off() || kind<1 || kind>5) { return r; }
    float y[2]={0};
    if (kind==5) {
        /* Ld=.4 mH, Lq=.6 mH, θ=45°；第二组为各向同性。 */
        const float anisotropic[8]={2083.3333f,416.6667f,-2083.3333f,-416.6667f,
                                   416.6667f,2083.3333f,-416.6667f,-2083.3333f};
        const float isotropic[8]={2500,0,-2500,0,0,2500,0,-2500};
        uint32_t begin=TIM2->CNT;
        hfi_axis(anisotropic,1.0f,y);
        r.peak_ticks=TIM2->CNT-begin;
        r.angle_mdeg=(int32_t)lroundf(y[0]*180000.0f/pi);
        r.pass=fabsf(y[0]-pi/4)<0.001f && y[1]>.19f && y[1]<.21f;
        begin=TIM2->CNT;
        hfi_axis(isotropic,1.0f,y);
        uint32_t ticks=TIM2->CNT-begin;
        r.average_ticks=(ticks+r.peak_ticks)/2;
        if (ticks>r.peak_ticks) { r.peak_ticks=ticks; }
        r.frames=2; r.pass=r.pass && y[1]<.06f;
        return r;
    }
    const float omega=direction*40.0f*pi; /* 600 rpm、两对极 */
    float i[2]={1.5f,0}; uint64_t total=0;
    for (unsigned k=0;k<TEST_FRAMES;++k) {
        float angle=(k+1)*0.00005f*omega;
        float c=cosf(angle), s=sinf(angle);
        float next[2]={1.5f*c,1.5f*s};
        float v[2]={.2f*i[0]+8.0f*(next[0]-i[0])-.021f*omega*s,
                    .2f*i[1]+8.0f*(next[1]-i[1])+.021f*omega*c};
        step(kind,direction,v,next,&r,y,&total);
        if (!isfinite(y[0]) || !isfinite(y[1])) { return r; }
        if (k>=TEST_FRAMES-500) {
            float d=y[0]-angle;
            int32_t ae=(int32_t)(fabsf(atan2f(sinf(d),cosf(d)))*180000.0f/pi);
            int32_t se=(int32_t)(fabsf(y[1]-omega)*15000.0f/pi);
            if (ae>r.max_error_mdeg) { r.max_error_mdeg=ae; }
            if (se>r.max_error_mrpm) { r.max_error_mrpm=se; }
        }
        i[0]=next[0]; i[1]=next[1];
    }
    finish(&r,y,total);
    r.pass=r.pass && r.max_error_mdeg<5000 && r.max_error_mrpm<15000;
    return r;
}
