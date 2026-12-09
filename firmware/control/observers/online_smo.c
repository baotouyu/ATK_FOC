#include "selected.h"
#include <math.h>

static float predicted[2];
static bool initialized;

void selected_reset(void) { initialized = false; }

void selected_step(LivePllState *state, const ObserverSample *samples, int direction)
{
    ObserverInterval block = observer_interval(samples);
    float injection[2];
    for (unsigned k=0;k<2;++k) {
        if (!initialized) { predicted[k] = block.start_i[k]; }
        /* T/L=0.625 A/V；对边界层增益 6 V/A 作隐式更新，避免降采样后振荡。 */
        float free_current = predicted[k] + .625f*block.net_v[k];
        float correction = (6.f/(1.f+6.f*.625f))*(free_current-block.end_i[k]);
        injection[k] = fminf(18.f,fmaxf(-18.f,correction));
        predicted[k] = free_current - .625f*injection[k];
    }
    initialized = true;
    track_emf_vector(state,injection,direction,.0003683f+.0004f/6.f);
}
