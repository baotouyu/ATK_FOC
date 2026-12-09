#include "firewater.h"
#include "platform/platform.h"
#include "platform/motor.h"
#include "control/generated/AtkIfControl.h"
#include "control/observers/observer_bench.h"
#include <string.h>

/* 115200 8N1。两种帧的前三列始终是 U/V/W 电流 (mA)。 */
enum { FULL_PERIOD_MS = 20, CURRENT_PERIOD_MS = 2, FULL_COLUMNS = 27 };
static unsigned period_ms;
static uint32_t last_ms;

void firewater_command(const char *mode)
{
    if (strcmp(mode, "ON") == 0) {
        period_ms = FULL_PERIOD_MS;
        platform_log_write("OK SCOPE ON 50Hz 27ch\r\n");
    } else if (strcmp(mode, "CURRENT") == 0) {
        period_ms = CURRENT_PERIOD_MS;
        platform_log_write("OK SCOPE CURRENT 500Hz 3ch\r\n");
    } else if (strcmp(mode, "OFF") == 0) {
        period_ms = 0;
        platform_log_write("OK SCOPE OFF\r\n");
    } else {
        platform_log_write("ERR SCOPE expected ON/CURRENT/OFF\r\n");
    }
}

bool firewater_active(void)
{
    return period_ms != 0;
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
    uint32_t now = platform_millis();
    if (!period_ms || now - last_ms < period_ms) { return; }
    MotorStatus status;
    motor_read_status(&status);
    const MotorSample *s = &status.sample;
    int32_t values[FULL_COLUMNS] = {0};
    if (status.have_sample && s->currents_valid) {
        for (unsigned p = 0; p < 3; ++p) { values[p] = (int32_t)(1000 * s->current_a[p]); }
    }
    if (period_ms == CURRENT_PERIOD_MS) {
        last_ms = now;
        if (status.have_sample && s->currents_valid) { send_values(values, 3); }
        return;
    }
    if (status.state == MOTOR_RUNNING && status.have_sample) {
        ExtY_AtkIfControl_T y = AtkIfControl_Y;
        float target = AtkIfControl_U.Ref_rpm;
        /* 读取期间若被下一次 ADC 抢占，回到主循环重取，避免跨帧拼接。 */
        MotorSample check;
        if (!motor_read(&check) || s->sequence != check.sequence) { return; }
        values[8] = (int32_t)target;
        values[9] = (int32_t)y.Startup_Trace[0];
        values[10] = (int32_t)(1000 * y.Startup_Trace[1]);
        values[11] = (int32_t)y.Startup_Trace[2];
        values[12] = (int32_t)(1000 * y.Startup_Trace[3]);
        values[13] = (int32_t)(1000 * y.Idq_A[0]);
        values[14] = (int32_t)(1000 * y.Idq_A[1]);
        for (unsigned p = 0; p < 3; ++p) { values[15+p] = (int32_t)(1000 * y.Duty_abc[p]); }
    }
    last_ms = now;
    values[3] = status.state == MOTOR_OFF ? MOTOR_OFF : status.measuring ? 3 : status.state;
    values[4] = status.faults;
    if (status.have_sample) {
        float temp;
        values[5] = (int32_t)(1000 * s->bus_v);
        values[6] = motor_temperature_c(s->temperature_adc, &temp) ? (int32_t)(100 * temp) : -32768;
        values[7] = s->currents_valid;
        for (unsigned p = 0; p < 3; ++p) { values[18+p] = (int32_t)(1000 * s->phase_ground_v[p]); }
        values[21] = s->measured_mask;
    } else {
        values[6] = -32768;
    }
    ObserverLive pll = observer_live_status();
    values[22] = pll.updates;
    values[23] = (int32_t)pll.rpm;
    values[24] = (int32_t)(1000 * pll.angle_rad);
    values[25] = pll.late;
    values[26] = pll.worst_ticks;
    send_values(values, FULL_COLUMNS);
}
