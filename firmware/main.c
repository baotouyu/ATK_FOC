#include "platform/platform.h"
#include "firewater.h"
#include "platform/motor.h"
#include "control/if_control.h"
#include "control/observers/observer_bench.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

enum { KEY_RPM_START = 60, KEY_RPM_STEP = 60, KEY_RPM_MAX = 2800, KEY_DEBOUNCE_MS = 20 };
static const MotorLimits key_limits = {21.0f, 25.0f, 6.0f, 45.0f};
static int32_t key_target_rpm;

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
    MotorStatus status;
    motor_read_status(&status);
    float temperature;
    MotorState state = status.state;
    platform_log_write("ATK_FOC drive=");
    platform_log_write(status.measuring ? "OFF" : state == MOTOR_RUNNING ? "RUNNING" : state == MOTOR_ARMING ? "ARMING" : "OFF");
    if (status.have_sample) {
        const MotorSample sample = status.sample;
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
    log_integer(" faults=", (int32_t)status.faults);
    if (status.faults & MOTOR_FAULT_BUS) {
        MotorTiming t;
        motor_read_timing(&t);
        log_integer(" trip_bus_mV=", (int32_t)(1000.0f * t.bus_fault_v));
        log_integer(" trip_min_mV=", (int32_t)(1000.0f * t.bus_min_v));
        log_integer(" trip_max_mV=", (int32_t)(1000.0f * t.bus_max_v));
        log_integer(" trip_seq=", (int32_t)t.bus_fault_sequence);
    }
    if (status.faults & MOTOR_FAULT_CURRENT) {
        MotorTiming t;
        motor_read_timing(&t);
        const MotorSample *s = &t.current_fault_sample;
        log_integer(" trip_seq=", (int32_t)s->sequence);
        log_integer(" trip_iu_mA=", (int32_t)(1000.0f * s->current_a[0]));
        log_integer(" trip_iv_mA=", (int32_t)(1000.0f * s->current_a[1]));
        log_integer(" trip_iw_mA=", (int32_t)(1000.0f * s->current_a[2]));
        log_integer(" trip_limit_mA=", (int32_t)(1000.0f * t.current_limit_a));
        log_integer(" trip_mask=", s->measured_mask);
        log_integer(" trip_bus_mV=", (int32_t)(1000.0f * s->bus_v));
    }
    if (key_target_rpm && state != MOTOR_OFF) { log_integer(" key_target_rpm=", key_target_rpm); }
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
    log_integer(" shifted_frames=", t.shifted_frames);
    log_integer(" max_shift_ticks=", t.max_shift_ticks);
    if (t.window_fault) {
        log_integer(" window_fault_seq=", t.window_fault_sequence);
        log_integer(" req_ccr_u=", t.window_fault_ccr[0]);
        log_integer(" req_ccr_v=", t.window_fault_ccr[1]);
        log_integer(" req_ccr_w=", t.window_fault_ccr[2]);
    }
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

/* RAM 记录仅在停机后导出。按行匀速传，留出 USB 串口与上位机终端的处理时间。 */
static void end_capture_row(void)
{
    uint32_t start = platform_millis();
    platform_log_write("\r\n");
    while (platform_millis() == start) { platform_idle(); }
}

static void log_trace(void)
{
    if (!motor_is_off()) { platform_log_write("ERR TRACE busy\r\n"); return; }
    const IfTraceRow *rows;
    float rpm;
    unsigned count = if_control_trace(&rows, &rpm);
    if (!count) { platform_log_write("ERR TRACE empty\r\n"); return; }
    log_integer("TRACE rows=", (int32_t)count);
    log_integer(" rpm=", (int32_t)rpm);
    log_integer(" faults=", (int32_t)motor_faults());
    platform_log_write("\r\n");
    log_timing();
    platform_log_write("time_us,sequence,stage,field_mrpm,angle_urad,bus_mV,measured_mask,"
                       "iu_mA,iv_mA,iw_mA,id_ref_mA,id_mA,iq_ref_mA,iq_mA,ccr_ticks\r\n");
    for (unsigned i = 0; i < count; ++i) {
        const IfTraceRow *r = &rows[i];
        if (firewater_active()) { platform_log_write("TRACE_ROW "); }
        log_integer("", (int32_t)r->time_us);
        log_integer(",", (int32_t)r->sequence);
        log_integer(",", r->stage);
        log_integer(",", (int32_t)(1000.0f * r->field_rpm));
        log_integer(",", (int32_t)(1000000.0f * r->angle_rad));
        log_integer(",", (int32_t)(1000.0f * r->bus_v));
        log_integer(",", r->measured_mask);
        for (unsigned p = 0; p < 3; ++p) {
            log_integer(",", (int32_t)(1000.0f * r->current_a[p]));
        }
        log_integer(",", (int32_t)(1000.0f * r->id_ref));
        log_integer(",", (int32_t)(1000.0f * r->id));
        platform_log_write(",0"); /* 部署模型 IF_Zero 为 q 轴给定。 */
        log_integer(",", (int32_t)(1000.0f * r->iq));
        log_integer(",", r->remaining);
        end_capture_row();
    }
    platform_log_write("END TRACE\r\n");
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

static void start_drive(bool from_key, bool timed)
{
    if (!motor_is_off()) { platform_log_write("ERR START busy\r\n"); return; }
    bool ok = if_control_key_start(KEY_RPM_START, &key_limits, timed ? 60000u : 0u);
    key_target_rpm = ok ? KEY_RPM_START : 0;
    if (ok) {
        log_integer(from_key ? "OK KEY0 START target_rpm=" : "OK START target_rpm=", key_target_rpm);
    } else {
        log_integer(from_key ? "ERR KEY0 blockers=" : "ERR START blockers=", motor_start_blockers());
    }
    platform_log_write("\r\n");
}

static void step_speed(bool increase, bool from_key)
{
    if (key_target_rpm && !motor_is_off()) {
        int32_t next = key_target_rpm;
        if (increase) {
            next += KEY_RPM_STEP;
            if (next > KEY_RPM_MAX) { next = KEY_RPM_MAX; }
        } else if (next > KEY_RPM_START) {
            /* 回到严格小于当前给定的上一档，包括 2800 → 2760。 */
            next = KEY_RPM_START + (next - KEY_RPM_START - 1) / KEY_RPM_STEP * KEY_RPM_STEP;
        }
        if (if_control_set_field_rpm((float)next)) {
            key_target_rpm = next;
            const char *label = from_key ? "OK KEY target_rpm=" :
                                (increase ? "OK UP target_rpm=" : "OK DOWN target_rpm=");
            log_integer(label, next);
            platform_log_write("\r\n");
            return;
        }
    }
    if (!from_key) { platform_log_write("ERR SPEED inactive\r\n"); }
}

static void handle_observer(const char *args)
{
    if (strcmp(args,"CONFIG")==0) {
        platform_log_write("OBS CONFIG observer=" ATK_OBSERVER_NAME "\r\n");
        return;
    }
    if (strcmp(args,"LIVE")==0) {
        ObserverLive data=observer_live_status();
        log_integer("OBS LIVE hz=",4000);
        log_integer(" updates=",data.updates);
        log_integer(" late=",data.late);
        log_integer(" max_latency_ticks=",data.worst_ticks);
        log_integer(" rpm_milli=",(int32_t)(1000*data.rpm));
        log_integer(" angle_urad=",(int32_t)(1000000*data.angle_rad));
        log_integer(" mode=",data.mode);
        log_integer(" handoffs=",data.handoffs);
        log_integer(" load_mrad=",(int32_t)(1000*data.load_angle));
        platform_log_write(" observer=" ATK_OBSERVER_NAME " source=");
        if (data.mode==2) {
#if ATK_OBSERVER_ID == 5
            platform_log_write("EMF_PLL");
#else
            platform_log_write(ATK_OBSERVER_NAME);
#endif
        } else if (data.mode==4) { platform_log_write("HFI"); }
        else if (data.mode==1) { platform_log_write("IF"); }
        else if (data.mode==3) { platform_log_write("INVALID"); }
        else { platform_log_write("CAPTURE"); }
#if ATK_OBSERVER_ID == 5
        log_integer(" hfi_windows=",data.hfi_windows);
        log_integer(" contrast_permille=",(int32_t)(1000*data.hfi_contrast));
        log_integer(" axis_mrad=",(int32_t)(1000*data.hfi_axis));
        log_integer(" trace_invH=",(int32_t)data.hfi_trace);
        log_integer(" asym_permille=",(int32_t)(1000*data.hfi_asymmetry));
        log_integer(" hfi_handoffs=",data.hfi_handoffs);
#endif
        platform_log_write("\r\n");
        return;
    }
    if (!motor_is_off()) { platform_log_write("ERR OBS busy\r\n"); return; }
    if (strcmp(args, "DATA")==0) {
        ObserverCapture data = observer_capture_data();
        if (!data.drive_count && !data.coast_count) { platform_log_write("ERR OBS empty\r\n"); return; }
        log_integer("OBS DATA rpm=", data.rpm);
        log_integer(" rows=", data.drive_count);
        log_integer(" first_seq=", data.first_sequence);
        log_integer(" coast_rows=", data.coast_count);
        platform_log_write("\r\nsample,iu_ma,iv_ma,iw_ma,ccr_u_minus_v,ccr_w_minus_v,bus_mv\r\n");
        for (unsigned n=0; n<data.drive_count; ++n) {
            const ObserverSample *s = &data.drive[n];
            if (firewater_active()) { platform_log_write("DRIVE_ROW "); }
            log_integer("", n);
            for (unsigned phase=0; phase<3; ++phase) { log_integer(",",s->current_ma[phase]); }
            log_integer(",",s->u_minus_v);
            log_integer(",",s->w_minus_v);
            log_integer(",",s->bus_mv);
            end_capture_row();
        }
        platform_log_write("sequence,u_mv,v_mv,w_mv\r\n");
        for (unsigned n=0; n<data.coast_count; ++n) {
            const CoastSample *s = &data.coast[n];
            if (firewater_active()) { platform_log_write("COAST_ROW "); }
            log_integer("",s->sequence);
            for (unsigned phase=0; phase<3; ++phase) { log_integer(",",(int32_t)(1000*s->phase_v[phase])); }
            end_capture_row();
        }
        platform_log_write("END OBS DATA\r\n");
        return;
    }
    bool mid_speed = strcmp(args,"JOG 600")==0 || strcmp(args,"JOG -600")==0;
    if (mid_speed || strcmp(args,"JOG 60")==0 || strcmp(args,"JOG -60")==0) {
        int rpm = mid_speed ? 600 : 60;
        if (observer_capture_start(args[4]=='-' ? -rpm : rpm,&key_limits)) {
            key_target_rpm=0;
            platform_log_write(mid_speed ? "OK OBS JOG 900ms\r\n" : "OK OBS JOG 500ms\r\n");
        } else {
            log_integer("ERR OBS blockers=",motor_start_blockers());
            platform_log_write("\r\n");
        }
        return;
    }
    bool test=strncmp(args,"TEST ",5)==0;
    if (!test && strncmp(args,"RUN ",4)!=0) { platform_log_write("ERR OBS command\r\n"); return; }
    const char *id=args+(test ? 5 : 4);
    if (*id<'1' || *id>(test ? '5' : '4') || id[1]) { platform_log_write("ERR OBS id\r\n"); return; }
    unsigned kind=*id-'0';
    for (int dir=1; dir>=((test && kind<5) ? -1 : 1); dir-=2) {
        ObserverResult r=test ? observer_selftest(kind,dir) : observer_replay(kind);
        if (!r.frames) { platform_log_write("ERR OBS empty\r\n"); return; }
        log_integer(test ? "OBS TEST id=" : "OBS RUN id=",kind);
        if (test && kind<5) { log_integer(" dir=",dir); }
        log_integer(" frames=",r.frames);
        log_integer(" angle_mdeg=",r.angle_mdeg);
        log_integer(" rpm=",r.rpm);
        log_integer(" avg_ticks=",r.average_ticks);
        log_integer(" peak_ticks=",r.peak_ticks);
        if (test) {
            if (kind<5) {
                log_integer(" max_error_mdeg=",r.max_error_mdeg);
                log_integer(" max_error_mrpm=",r.max_error_mrpm);
            }
            log_integer(" pass=",r.pass);
        } else {
            log_integer(" finite=",r.pass);
        }
        platform_log_write("\r\n");
    }
}

static void handle_command(const char *line)
{
    if (strncmp(line, "SCOPE ", 6) == 0) {
        firewater_command(line + 6);
        return;
    } else if (strcmp(line, "STOP") == 0) {
        motor_disable();
        key_target_rpm = 0;
        platform_log_write("OK STOP\r\n");
    } else if (strcmp(line, "START") == 0 || strcmp(line, "START TEST") == 0) {
        start_drive(false, strcmp(line, "START TEST") == 0);
    } else if (strcmp(line, "UP") == 0 || strcmp(line, "DOWN") == 0) {
        step_speed(strcmp(line, "UP") == 0, false);
    } else if (strncmp(line, "OBS ", 4) == 0) {
        handle_observer(line+4);
    } else if (strcmp(line, "STATUS") == 0) {
        platform_log_write("OK STATUS\r\n");
        log_timing();
    } else if (strcmp(line, "TRACE") == 0) {
        log_trace();
    } else if (strcmp(line, "CLEAR") == 0) {
        platform_log_write(motor_clear_fault() ? "OK CLEAR\r\n" : "ERR CLEAR\r\n");
    } else {
        int32_t args[5];
        bool measuring = strncmp(line, "TIMING ", 7) == 0;
        if (!measuring && strncmp(line, "JOG ", 4) != 0) {
            platform_log_write("ERR COMMAND\r\n");
            return;
        }
        if (!motor_is_off()) {
            platform_log_write("ERR JOG busy\r\n");
            return;
        }
        const char *fields = line + (measuring ? 6 : 3);
        MotorLimits limits = key_limits;
        if (parse_jog(fields, args)) {
            limits = (MotorLimits){args[1] / 1000.0f, args[2] / 1000.0f, args[3] / 1000.0f, (float)args[4]};
        } else {
            char *end;
            long rpm = strtol(fields, &end, 10);
            if (*end || !rpm || rpm < -KEY_RPM_MAX || rpm > KEY_RPM_MAX) {
                platform_log_write("ERR COMMAND\r\n");
                return;
            }
            args[0] = (int32_t)rpm;
        }
        bool accepted = measuring ? if_control_measure((float)args[0], &limits, 500u)
                                  : if_control_jog((float)args[0], &limits, 500u);
        if (accepted) {
            key_target_rpm = 0;
            platform_log_write(measuring ? "OK TIMING 500ms\r\n" : "OK JOG 500ms\r\n");
        } else {
            log_integer("ERR JOG blockers=", (int32_t)motor_start_blockers());
            platform_log_write("\r\n");
        }
    }
    log_measurements();
}

/* 上电视作三键已按住，先稳定松开才接受新按下沿。长按仅触发一次。 */
static uint8_t key_presses(uint32_t now, uint8_t raw)
{
    static uint8_t candidate = 7u, stable = 7u;
    static uint32_t changed[3];
    uint8_t presses = 0;
    for (unsigned i = 0; i < 3; ++i) {
        uint8_t bit = (uint8_t)(1u << i);
        if ((raw ^ candidate) & bit) {
            candidate ^= bit;
            changed[i] = now;
        } else if (((stable ^ candidate) & bit) && now - changed[i] >= KEY_DEBOUNCE_MS) {
            stable ^= bit;
            presses |= stable & bit;
        }
    }
    return presses;
}

static void poll_keys(void)
{
    static uint32_t last_poll;
    uint32_t now = platform_millis();
    if (now == last_poll) { return; }
    last_poll = now;
    uint8_t raw = platform_keys_down();
    uint8_t pressed = key_presses(now, raw);
    if (!pressed) { return; }
    if (pressed & 1u) {
        if (!motor_is_off()) {
            motor_disable();
            key_target_rpm = 0;
            platform_log_write("OK KEY0 STOP\r\n");
        } else if (raw == 1u) {
            start_drive(true, false);
        }
        return;
    }
    if (raw == 2u || raw == 4u) { step_speed(raw == 2u, true); }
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
            line[length++] = (char)(byte >= 'a' && byte <= 'z' ? byte - 'a' + 'A' : byte);
        }
    }
}

int main(void)
{
    platform_init();
    motor_init();
    uint32_t last_log = platform_millis() - 1000u;
    uint32_t last_faults = 0;
    for (;;) {
        poll_keys();
        poll_commands();
        firewater_poll();
        uint32_t now = platform_millis();
        uint32_t faults = motor_faults();
        if ((!firewater_active() && now - last_log >= 1000u) || faults != last_faults) {
            last_faults = faults;
            last_log = now;
            log_measurements();
        }
        platform_idle();
    }
}
