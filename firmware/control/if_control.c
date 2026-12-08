#include "if_control.h"
#include "generated/AtkIfControl.h"
#include <math.h>

static float target_rpm;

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

static bool start(float field_rpm, const MotorLimits *limits, uint32_t duration_ms, bool measuring)
{
    if (!motor_is_off() || !isfinite(field_rpm)) { return false; }
    AtkIfControl_initialize();
    target_rpm = field_rpm;
    if (measuring) { return motor_measure_for(if_control_step, limits, duration_ms); }
    if (duration_ms) { return motor_enable_for(if_control_step, limits, duration_ms); }
    return motor_enable(if_control_step, limits);
}

bool if_control_start(float field_rpm, const MotorLimits *limits)
{
    return start(field_rpm, limits, 0u, false);
}

bool if_control_jog(float field_rpm, const MotorLimits *limits, uint32_t duration_ms)
{
    return duration_ms && field_rpm != 0.0f && start(field_rpm, limits, duration_ms, false);
}

bool if_control_measure(float field_rpm, const MotorLimits *limits, uint32_t duration_ms)
{
    return duration_ms && field_rpm != 0.0f && start(field_rpm, limits, duration_ms, true);
}
