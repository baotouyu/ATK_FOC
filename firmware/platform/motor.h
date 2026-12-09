#ifndef ATK_FOC_MOTOR_H
#define ATK_FOC_MOTOR_H

#include <stdbool.h>
#include <stdint.h>

enum {
    MOTOR_FAULT_CLOCK = 1u, MOTOR_FAULT_BREAK = 2u, MOTOR_FAULT_SAMPLE = 4u,
    MOTOR_FAULT_BUS = 8u, MOTOR_FAULT_CURRENT = 16u, MOTOR_FAULT_TIMING = 32u,
    MOTOR_FAULT_COMMAND = 64u, MOTOR_FAULT_TEMPERATURE = 128u
};

typedef struct {
    uint32_t sequence;           /* 每个采样周期递增，自然回绕 */
    uint32_t captured_ms;        /* 转换完成时的毫秒时基，供前台判断新鲜度 */
    float current_a[3];          /* U/V/W，正方向为逆变器到电机 */
    float phase_ground_v[3];     /* 三相端子对直流负端的滤波电压 */
    float bus_v;
    uint16_t temperature_adc;
    uint8_t measured_mask;       /* 位 0/1/2 对应 U/V/W 直接有效采样 */
    bool currents_valid;         /* 三相直接有效或由两相重构 */
} MotorSample;

typedef struct {
    float bus_min_v, bus_max_v;
    float current_max_a;
    float board_max_c;
} MotorLimits;

/* 在 ADC 中断内执行。填写下一周期的 U/V/W 占空比；返回 false 请求故障关断。
 * slow_tick 每五帧为真。回调仅在显式使能之后运行。 */
typedef bool (*MotorStep)(const MotorSample *sample, bool slow_tick, float duty[3]);
/* 成功写完三相 CCR 后调用，count 为本次运行从 1 开始的提交序号。 */
typedef void (*MotorCommit)(const MotorSample *sample, uint32_t count, uint16_t remaining);
/* 仅在功率输出关闭且 ADC 帧完整时调用。返回 false 或下一次使能时结束。 */
void motor_watch_off_samples(bool (*watch)(const MotorSample *sample));
bool motor_run_traced_for(MotorStep step, const MotorLimits *limits, uint32_t duration_ms,
                          bool measuring, MotorCommit observe);
bool motor_enable_observed(MotorStep step, const MotorLimits *limits, MotorCommit observe);

typedef enum { MOTOR_OFF, MOTOR_ARMING, MOTOR_RUNNING } MotorState;
MotorState motor_state(void);

typedef struct {
    MotorState state;
    uint32_t faults;
    bool measuring, have_sample;
    MotorSample sample;
} MotorStatus;
/* 状态、故障位和最近采样取自同一次前台快照。 */
void motor_read_status(MotorStatus *result);
uint32_t motor_sample_sequence(void);

typedef enum { TIMING_OK, TIMING_CCR_DEADLINE, TIMING_ADC_READY, TIMING_VALLEY_EMPTY } MotorTimingReason;
typedef struct {
    uint32_t sequence, adc_cycles, adc_cnt, adc_status;
    uint32_t call_cycles, control_cycles, ccr_cycles;
    bool called;
    /* 0 等待 ADC，1 已进 ADC，2 控制器已返回，3 已写 CCR。 */
    uint8_t stage;
} MotorFrameTiming;
typedef struct {
    MotorTimingReason reason;
    MotorState state;
    bool ready, down, uif, moe, gate;
    uint32_t cnt, cycles;
    MotorFrameTiming frame;
} MotorTimingFault;
typedef struct {
    MotorTimingFault first;
    MotorFrameTiming tightest;
    uint32_t valley_cycles;
    bool valley_seen;
    uint32_t commits, min_ticks;
    bool measuring;
    uint32_t bus_fault_sequence;
    float bus_fault_v, bus_min_v, bus_max_v;
    MotorSample current_fault_sample;
    float current_limit_a;
    uint32_t shifted_frames, window_fault_sequence;
    uint16_t max_shift_ticks, window_fault_ccr[3];
    bool window_fault;
} MotorTiming;
void motor_read_timing(MotorTiming *result);

/* 以下接口供前台调用。初始化只启动测量和时基，功率级保持关闭。 */
void motor_init(void);
bool motor_read(MotorSample *sample);
bool motor_temperature_c(uint16_t raw, float *degrees_c);
bool motor_enable(MotorStep step, const MotorLimits *limits);
/* 非零时长从请求被接受时计时，由 PWM 更新中断执行关断。 */
bool motor_enable_for(MotorStep step, const MotorLimits *limits, uint32_t duration_ms);
/* 共用 ADC、控制器、CCR 和全部检查，计时期间始终关闭两个输出使能。 */
bool motor_measure_for(MotorStep step, const MotorLimits *limits, uint32_t duration_ms);
/* 最近一次使能请求被拒绝的原因，沿用 MOTOR_FAULT 位值。 */
uint32_t motor_start_blockers(void);
bool motor_is_off(void);
bool motor_measuring(void);
void motor_disable(void);
bool motor_clear_fault(void);
uint32_t motor_faults(void);

#endif
