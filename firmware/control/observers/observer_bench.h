#ifndef ATK_OBSERVER_BENCH_H
#define ATK_OBSERVER_BENCH_H
#include "platform/motor.h"

typedef struct {
    uint32_t frames, peak_ticks, average_ticks;
    int32_t rpm, angle_mdeg, max_error_mdeg, max_error_mrpm;
    bool pass;
} ObserverResult;

ObserverResult observer_selftest(unsigned kind, int direction);
typedef struct {
    int16_t current_ma[3], u_minus_v, w_minus_v;
    uint16_t bus_mv;
} ObserverSample;
typedef struct {
    uint32_t sequence;
    float phase_v[3];
} CoastSample;
typedef struct {
    const ObserverSample *drive;
    const CoastSample *coast;
    uint32_t drive_count, coast_count, first_sequence;
    int rpm;
} ObserverCapture;
bool observer_capture_start(int rpm, const MotorLimits *limits);
ObserverCapture observer_capture_data(void);
ObserverResult observer_replay(unsigned kind);
typedef struct {
    uint32_t updates, late, worst_ticks;
    float rpm, angle_rad;
    uint32_t handoffs;
    int mode;  /* 0 采集，1 I-F，2 中高速接管，3 反馈异常，4 HFI 接管。 */
    float load_angle;
    uint32_t hfi_windows, hfi_handoffs;
    float hfi_contrast, hfi_axis;
#if ATK_OBSERVER_ID == 5
    float hfi_trace, hfi_asymmetry;
#endif
} ObserverLive;
ObserverLive observer_live_status(void);
#endif
