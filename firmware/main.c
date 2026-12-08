#include "platform/platform.h"
#include "platform/motor.h"
#include "control/if_control.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

/* 前台按整数单位输出，避免在电流中断中格式化或等待串口。 */
static void log_integer(const char *label, int32_t value)
{
    char text[12];
    char *end = &text[sizeof text - 1];
    uint32_t magnitude = value < 0 ? 0u - (uint32_t)value : (uint32_t)value;
    *end = '\0';
    do {
        *--end = (char)('0' + magnitude % 10u);
        magnitude /= 10u;
    } while (magnitude);
    if (value < 0) { *--end = '-'; }
    platform_log_write(label);
    platform_log_write(end);
}

static void log_measurements(void)
{
    MotorSample sample;
    float temperature;
    MotorState state = motor_state();
    platform_log_write("ATK_FOC drive=");
    platform_log_write(motor_measuring() ? "OFF" : state == MOTOR_RUNNING ? "RUNNING" : state == MOTOR_ARMING ? "ARMING" : "OFF");
    if (motor_read(&sample)) {
        log_integer(" bus_mV=", (int32_t)(sample.bus_v * 1000.0f));
        log_integer(" currents_valid=", sample.currents_valid);
        if (sample.currents_valid) {
            log_integer(" iu_mA=", (int32_t)(sample.current_a[0] * 1000.0f));
            log_integer(" iv_mA=", (int32_t)(sample.current_a[1] * 1000.0f));
            log_integer(" iw_mA=", (int32_t)(sample.current_a[2] * 1000.0f));
        }
        if (motor_temperature_c(sample.temperature_adc, &temperature)) {
            log_integer(" board_cC=", (int32_t)(temperature * 100.0f));
        }
    }
    log_integer(" faults=", (int32_t)motor_faults());
    platform_log_write("\r\n");
}

static void log_timing(void)
{
    MotorTiming t;
    motor_read_timing(&t);
    log_integer("TIMING gates_inhibited=", t.measuring);
    log_integer(" commits=", t.commits);
    if (t.commits) {
        log_integer(" min_ccr_ticks=", t.min_ticks);
        log_integer(" min_seq=", t.tightest.sequence);
        log_integer(" min_adc_to_call=", t.tightest.call_cycles - t.tightest.adc_cycles);
        log_integer(" min_adc_to_control=", t.tightest.control_cycles - t.tightest.adc_cycles);
        log_integer(" min_adc_to_ccr=", t.tightest.ccr_cycles - t.tightest.adc_cycles);
        if (t.valley_seen) {
            log_integer(" min_adc_to_valley_irq=", t.valley_cycles - t.tightest.adc_cycles);
        }
    }
    log_integer(" first=", t.first.reason);
    if (t.first.reason) {
        MotorTimingFault *f = &t.first;
        log_integer(" state=", f->state);
        log_integer(" seq=", f->frame.sequence);
        log_integer(" ready=", f->ready);
        log_integer(" stage=", f->frame.stage);
        log_integer(" adc_csr=", f->frame.adc_status);
        log_integer(" adc_cnt=", f->frame.adc_cnt);
        if (f->frame.stage && f->frame.called) {
            log_integer(" adc_to_call=", f->frame.call_cycles - f->frame.adc_cycles);
        }
        if (f->frame.stage >= 2) {
            log_integer(" adc_to_control=", f->frame.control_cycles - f->frame.adc_cycles);
        }
        if (f->frame.stage >= 3) {
            log_integer(" adc_to_ccr=", f->frame.ccr_cycles - f->frame.adc_cycles);
        }
        if (f->frame.stage) { log_integer(" adc_to_trip=", f->cycles - f->frame.adc_cycles); }
        log_integer(" cnt=", f->cnt);
        log_integer(" down=", f->down);
        log_integer(" uif=", f->uif);
        log_integer(" moe=", f->moe);
        log_integer(" gate=", f->gate);
    }
    platform_log_write("\r\n");
}

/* JOG 的五个十进制整数依次为 rpm、母线下限/上限 mV、相电流上限 mA、板温上限 °C。 */
static bool parse_jog(const char *args, int32_t values[5])
{
    for (unsigned i = 0; i < 5; ++i) {
        if (*args != ' ') { return false; }
        while (*args == ' ') { ++args; }
        const char *digit = (*args == '-' || *args == '+') ? args + 1 : args;
        if (*digit < '0' || *digit > '9') { return false; }
        errno = 0;
        char *end;
        long value = strtol(args, &end, 10);
        if (errno == ERANGE || value < INT32_MIN || value > INT32_MAX) { return false; }
        values[i] = (int32_t)value;
        args = end;
    }
    return *args == '\0' && values[0] != 0;
}

static void handle_command(const char *line)
{
    if (strcmp(line, "STOP") == 0) {
        motor_disable();
        platform_log_write("OK STOP\r\n");
    } else if (strcmp(line, "STATUS") == 0) {
        platform_log_write("OK STATUS\r\n");
        log_timing();
    } else if (strcmp(line, "CLEAR") == 0) {
        platform_log_write(motor_clear_fault() ? "OK CLEAR\r\n" : "ERR CLEAR\r\n");
    } else {
        int32_t args[5];
        bool measuring = strncmp(line, "TIMING ", 7) == 0;
        if ((!measuring && strncmp(line, "JOG ", 4) != 0) || !parse_jog(line + (measuring ? 6 : 3), args)) {
            platform_log_write("ERR COMMAND\r\n");
            return;
        }
        if (!motor_is_off()) {
            platform_log_write("ERR JOG busy\r\n");
            return;
        }
        MotorLimits limits = {args[1] / 1000.0f, args[2] / 1000.0f, args[3] / 1000.0f, (float)args[4]};
        bool accepted = measuring ? if_control_measure((float)args[0], &limits, 500u)
                                  : if_control_jog((float)args[0], &limits, 500u);
        if (accepted) {
            platform_log_write(measuring ? "OK TIMING 500ms\r\n" : "OK JOG 500ms\r\n");
        } else {
            log_integer("ERR JOG blockers=", (int32_t)motor_start_blockers());
            platform_log_write("\r\n");
        }
    }
    log_measurements();
}

static void poll_commands(void)
{
    static char line[80];
    static unsigned length;
    static bool discard;
    int byte;
    while ((byte = platform_read_char()) != PLATFORM_RX_EMPTY) {
        if (byte == '\r' || byte == '\n') {
            if (discard) {
                platform_log_write("ERR FRAME\r\n");
            } else if (length) {
                line[length] = '\0';
                handle_command(line);
            }
            length = 0;
            discard = false;
        } else if (byte < ' ' || byte > '~' || length == sizeof line - 1u) {
            discard = true;
        } else if (!discard) {
            line[length++] = (char)byte;
        }
    }
}

int main(void)
{
    platform_init();
    motor_init();
    uint32_t last_log = platform_millis() - 1000u;
    for (;;) {
        poll_commands();
        uint32_t now = platform_millis();
        if (now - last_log >= 1000u) {
            last_log = now;
            log_measurements();
        }
        platform_idle();
    }
}
