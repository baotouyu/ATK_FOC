#ifndef ATK_LIVE_PLL_H
#define ATK_LIVE_PLL_H

#include "observer_bench.h"

enum { LIVE_PLL_STRIDE = 5 };  /* 20 kHz ADC，4 kHz 估算。 */
typedef struct {
    float emf[2], angle, omega, phase_error;
} LivePllState;

/* samples[0] 是上一区间末帧，samples[1..5] 是本区间内的连续 ADC 帧。 */
void live_pll_step(LivePllState *state, const ObserverSample *samples, int direction);
/* 区间伏秒扣除电阻压降；电流全部使用 A。 */
typedef struct { float net_v[2], start_i[2], end_i[2]; } ObserverInterval;
ObserverInterval observer_interval(const ObserverSample *samples);
void track_emf_vector(LivePllState *state, const float emf[2], int direction, float lag);

#endif
