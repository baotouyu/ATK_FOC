#include "firewater.h"
#include "platform/platform.h"
#include "platform/motor.h"
#include "control/generated/AtkIfControl.h"
#include "control/observers/observer_bench.h"
#include <string.h>

/* 20 kHz ADC 分频。前三列始终为同一采样帧的 U/V/W 电流 (mA)。 */
enum { FULL_STRIDE = 40, WAVE_STRIDE = 10, CURRENT_STRIDE = 5, FULL_COLUMNS = 27 };
static unsigned stride = WAVE_STRIDE;
static uint32_t last_slot;

void firewater_command(const char *mode)
{
    if (strcmp(mode, "ON") == 0) {
        stride = FULL_STRIDE;
        platform_log_write("OK SCOPE ON 500Hz 27ch\r\n");
    } else if (strcmp(mode, "WAVE") == 0) {
        stride = WAVE_STRIDE;
        platform_log_write("OK SCOPE WAVE 2000Hz 10ch\r\n");
    } else if (strcmp(mode, "CURRENT") == 0) {
        stride = CURRENT_STRIDE;
        platform_log_write("OK SCOPE CURRENT 4000Hz 3ch\r\n");
    } else if (strcmp(mode, "OFF") == 0) {
        stride = 0;
        platform_log_write("OK SCOPE OFF\r\n");
    } else {
        platform_log_write("ERR SCOPE expected WAVE/ON/CURRENT/OFF\r\n");
        return;
    }
    last_slot = motor_sample_sequence();
}

bool firewater_active(void)
{
    return stride != 0;
}

/* 等价于 printf("%ld,%ld,...\r\n")，前台组帧，避免引入浮点 printf。 */
static void send_values(const int32_t *values, unsigned count)
{
    char line[FULL_COLUMNS * 12 + 1];
    char *out = line;
    for (unsigned i = 0; i < count; ++i) {
        int32_t value = values[i];
        if (value < 0) { *out++ = '-'; }
        uint32_t magnitude = value < 0 ? 0u - (uint32_t)value : (uint32_t)value;
        char *first = out;
        do {
            *out++ = (char)('0' + magnitude % 10u);
            magnitude /= 10u;
        } while (magnitude);
        for (char *end = out - 1; first < end; ++first, --end) {
            char temp = *first;
            *first = *end;
            *end = temp;
        }
        *out++ = i + 1 == count ? '\r' : ',';
    }
    *out++ = '\n';
    platform_wave_write(line, (unsigned)(out - line));
}

void firewater_poll(void)
{
    uint32_t sequence = motor_sample_sequence();
    if (!stride || sequence - last_slot < stride) { return; }
    MotorStatus status;
    motor_read_status(&status);
    const MotorSample *s = &status.sample;
    int32_t values[FULL_COLUMNS] = {0};
    if (status.have_sample && s->currents_valid) {
        for (unsigned p = 0; p < 3; ++p) { values[p] = (int32_t)(1000 * s->current_a[p]); }
    }
    if (status.have_sample) { sequence = s->sequence; }
    ExtY_AtkIfControl_T y = {0};
    float target = 0;
    if (stride != CURRENT_STRIDE && status.state == MOTOR_RUNNING && status.have_sample) {
        y = AtkIfControl_Y;
        target = AtkIfControl_U.Ref_rpm;
        /* 读取期间若被下一次 ADC 抢占，回到主循环重取，避免跨帧拼接。 */
        if (s->sequence != motor_sample_sequence()) { return; }
    }
    last_slot = sequence - (sequence - last_slot) % stride;
    if (stride == CURRENT_STRIDE) {
        if (status.have_sample && s->currents_valid) { send_values(values, 3); }
        return;
    }
    values[3] = status.state == MOTOR_OFF ? MOTOR_OFF : status.measuring ? 3 : status.state;
    values[4] = status.faults;
    bool valid = status.have_sample && s->currents_valid;
    ObserverLive pll = observer_live_status();
    if (stride == WAVE_STRIDE) {
        /* 10 列，保留有效位与 16 位序号，便于核实相邻点的真实采样间隔。 */
        values[5] = valid;
        values[6] = (int32_t)target;
        values[7] = (int32_t)y.Startup_Trace[2];
        values[8] = (int32_t)pll.rpm;
        values[9] = (uint16_t)sequence;
        send_values(values, 10);
        return;
    }
    float temp;
    values[5] = status.have_sample ? (int32_t)(1000 * s->bus_v) : 0;
    values[6] = status.have_sample && motor_temperature_c(s->temperature_adc, &temp)
                ? (int32_t)(100 * temp) : -32768;
    values[7] = valid;
    values[8] = (int32_t)target;
    values[9] = (int32_t)y.Startup_Trace[0];
    values[10] = (int32_t)(1000 * y.Startup_Trace[1]);
    values[11] = (int32_t)y.Startup_Trace[2];
    values[12] = (int32_t)(1000 * y.Startup_Trace[3]);
    values[13] = (int32_t)(1000 * y.Idq_A[0]);
    values[14] = (int32_t)(1000 * y.Idq_A[1]);
    for (unsigned p = 0; p < 3; ++p) { values[15+p] = (int32_t)(1000 * y.Duty_abc[p]); }
    if (status.have_sample) {
        for (unsigned p = 0; p < 3; ++p) { values[18+p] = (int32_t)(1000 * s->phase_ground_v[p]); }
        values[21] = s->measured_mask;
    }
    values[22] = pll.updates;
    values[23] = (int32_t)pll.rpm;
    values[24] = (int32_t)(1000 * pll.angle_rad);
    values[25] = pll.late;
    values[26] = pll.worst_ticks;
    send_values(values, FULL_COLUMNS);
}
