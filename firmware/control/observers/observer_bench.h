#ifndef ATK_OBSERVER_BENCH_H
#define ATK_OBSERVER_BENCH_H
#include "platform/motor.h"

typedef struct {
    uint32_t frames, peak_ticks, average_ticks;
    int32_t rpm, angle_mdeg, max_error_mdeg, max_error_mrpm;
    bool pass;
} ObserverResult;

ObserverResult observer_selftest(unsigned kind, int direction);
bool observer_capture_start(int direction, const MotorLimits *limits);
ObserverResult observer_replay(unsigned kind);
#endif
