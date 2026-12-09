#include "if_control.h"
#include "generated/AtkIfControl.h"
#include "observers/key_pll.h"
#include "observers/selected.h"
#include <math.h>
#include <stddef.h>

/* 前台更新，ADC 中断读取；F407 对齐的 32 位访问为单次传送。 */
static volatile float target_rpm;

/* 500 ms 点动，145–170 ms 每 50 µs 一行，其余每 1 ms 一行。 */
enum { TRACE_CAPACITY = 975 };
static IfTraceRow trace[TRACE_CAPACITY];
static volatile unsigned trace_count;
static float trace_rpm;

static void capture(const MotorSample *s, uint32_t count, uint16_t remaining)
{
    uint32_t index = count - 1u;
    if ((index < 2900u || index >= 3400u) && index % 20u != 0) { return; }
    if (trace_count == TRACE_CAPACITY) { return; }
    IfTraceRow *r = &trace[trace_count];
    r->time_us = index * 50u;
    r->sequence = s->sequence;
    r->remaining = remaining;
    r->measured_mask = s->measured_mask;
    r->bus_v = s->bus_v;
    for (unsigned i = 0; i < 3; ++i) { r->current_a[i] = s->current_a[i]; }
    r->field_rpm = AtkIfControl_Y.Startup_Trace[0];
    r->angle_rad = AtkIfControl_Y.Startup_Trace[1];
    r->stage = (uint8_t)AtkIfControl_Y.Startup_Trace[2];
    r->id_ref = AtkIfControl_Y.Startup_Trace[3];
    r->id = AtkIfControl_Y.Idq_A[0];
    r->iq = AtkIfControl_Y.Idq_A[1];
    ++trace_count;
}

unsigned if_control_trace(const IfTraceRow **rows, float *requested_rpm)
{
    *rows = trace;
    *requested_rpm = trace_rpm;
    return motor_is_off() ? trace_count : 0;
}

static bool if_control_step(const MotorSample *sample, bool slow_tick, float duty[3])
{
    (void)slow_tick; /* I-F 版本每个电流周期推进一次，没有闭环速度 PI。 */
    if (!sample->currents_valid || !isfinite(sample->bus_v) || sample->bus_v <= 0.0f) {
        return false;
    }
    AtkIfControl_U.Ref_rpm = target_rpm;
    AtkIfControl_U.Vdc_V = sample->bus_v;
    for (unsigned phase = 0; phase < 3; ++phase) {
        if (!isfinite(sample->current_a[phase])) { return false; }
        AtkIfControl_U.Current_abc_A[phase] = sample->current_a[phase];
    }
    AtkIfControl_step();
    for (unsigned phase = 0; phase < 3; ++phase) {
        duty[phase] = AtkIfControl_Y.Duty_abc[phase];
    }
    return true; /* 后端统一检查三相占空比、采样窗口及提交时限。 */
}

static bool key_step(const MotorSample *sample, bool slow_tick, float duty[3])
{
    float angle;
    int feedback = key_pll_angle(sample->sequence, &angle);
    if (feedback < 0) { return false; }
    if (feedback > 0) {
        /* 生成的模型先积分再 Park。预置上一帧角度，以 PLL 转子角加有界负载角
         * 控制当前矢量。电流 PI、速度斜坡和切回 I-F 时的相位连续。 */
        angle -= AtkIfControl_DW.speed * (0.20943951f * 0.00005f);
        if (angle < 0) { angle += 6.28318531f; }
        AtkIfControl_DW.angle = angle;
        AtkIfControl_DW.angleResidual = 0;
    }
    bool ok = if_control_step(sample, slow_tick, duty);
    if (feedback > 0) { AtkIfControl_Y.Startup_Trace[2] = feedback == 2 ? 6 : 5; }
#if ATK_OBSERVER_ID == 5
    if (ok) { hfi_inject(sample->sequence,AtkIfControl_Y.Startup_Trace[0],sample->bus_v,duty); }
#endif
    return ok;
}

static bool start(float field_rpm, const MotorLimits *limits, uint32_t duration_ms, bool measuring,
                  MotorCommit observe)
{
    if (!motor_is_off() || !isfinite(field_rpm)) { return false; }
    bool with_pll = observe == key_pll_collect;
    key_pll_reset(with_pll);
    AtkIfControl_initialize();
    target_rpm = field_rpm;
    unsigned previous = trace_count;
    trace_count = 0;
    MotorStep step = with_pll ? key_step : if_control_step;
    bool accepted = duration_ms
        ? motor_run_traced_for(step, limits, duration_ms, measuring, observe)
        : motor_enable_observed(step, limits, observe);
    if (accepted) { trace_rpm = field_rpm; }
    else { trace_count = previous; }
    return accepted;
}

bool if_control_key_start(float rpm, const MotorLimits *limits, uint32_t duration_ms)
{
    return rpm > 0 && start(rpm, limits, duration_ms, false, key_pll_collect);
}

bool if_control_start(float field_rpm, const MotorLimits *limits)
{
    return start(field_rpm, limits, 0u, false, NULL);
}

bool if_control_start_for(float field_rpm, const MotorLimits *limits, uint32_t duration_ms)
{
    return duration_ms && start(field_rpm, limits, duration_ms, false, NULL);
}

bool if_control_set_field_rpm(float field_rpm)
{
    if (motor_is_off() || !isfinite(field_rpm)) { return false; }
    target_rpm = field_rpm;
    return true;
}

bool if_control_jog(float field_rpm, const MotorLimits *limits, uint32_t duration_ms)
{
    return duration_ms && field_rpm != 0.0f && start(field_rpm, limits, duration_ms, false, capture);
}

bool if_control_measure(float field_rpm, const MotorLimits *limits, uint32_t duration_ms)
{
    return duration_ms && field_rpm != 0.0f && start(field_rpm, limits, duration_ms, true, capture);
}

bool if_control_capture_jog(float field_rpm, const MotorLimits *limits, uint32_t duration_ms, MotorCommit observe)
{
    return duration_ms && field_rpm != 0.0f && observe && start(field_rpm, limits, duration_ms, false, observe);
}
