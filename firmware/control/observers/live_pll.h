#ifndef ATK_LIVE_PLL_H
#define ATK_LIVE_PLL_H

#include "observer_bench.h"

enum { LIVE_PLL_STRIDE = 5 };  /* 20 kHz ADC，4 kHz 估算。 */
typedef struct {
    float emf[2], angle, omega, phase_error;
} LivePllState;

/* samples[0] 是上一区间末帧，samples[1..5] 是本区间内的连续 ADC 帧。 */
void live_pll_step(LivePllState *state, const ObserverSample *samples, int direction);

#endif
