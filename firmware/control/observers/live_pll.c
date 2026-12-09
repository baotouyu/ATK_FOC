#include "live_pll.h"
#include <math.h>

void live_pll_step(LivePllState *s, const ObserverSample *p, int direction)
{
    const float dt = LIVE_PLL_STRIDE * 50e-6f;
    const float alpha = 0.5068088f; /* 1-exp(-2π·450 Hz·250 µs) */
    float volt_uv = 0, volt_wv = 0;
    int32_t sum_alpha = 0, sum_beta = 0;
    for (unsigned j=1; j<=LIVE_PLL_STRIDE; ++j) {
        volt_uv += (float)p[j].bus_mv*p[j].u_minus_v;
        volt_wv += (float)p[j].bus_mv*p[j].w_minus_v;
        const int16_t *i = p[j-1].current_ma;
        sum_alpha += 2*i[0]-i[1]-i[2];
        sum_beta += i[1]-i[2];
    }
    const int16_t *start=p[0].current_ma, *end=p[LIVE_PLL_STRIDE].current_ma;
    int32_t du=end[0]-start[0], dv=end[1]-start[1], dw=end[2]-start[2];
    const float scale = 1.0f/(2100000.0f*LIVE_PLL_STRIDE);
    float ea = (2*volt_uv-volt_wv)*scale/3 - .2f*sum_alpha/(3000*LIVE_PLL_STRIDE)
             - (.0004f/dt)*(2*du-dv-dw)/3000;
    float eb = -volt_wv*scale*.57735027f - .2f*sum_beta*.00057735027f/LIVE_PLL_STRIDE
             - (.0004f/dt)*(dv-dw)*.00057735027f;
    s->emf[0] += alpha*(ea-s->emf[0]);
    s->emf[1] += alpha*(eb-s->emf[1]);
    float error=0;
    if (s->emf[0]*s->emf[0]+s->emf[1]*s->emf[1]>.12f*.12f) {
        float lag=dt*(.5f+(1-alpha)/alpha);
        float target=atan2f(-direction*s->emf[0],direction*s->emf[1])+atanf(s->omega*lag);
        error=remainderf(target-s->angle,6.283185307f);
        s->omega=fmaxf(-900,fminf(900,s->omega+dt*22500*error));
    }
    s->phase_error=error;
    s->angle=remainderf(s->angle+dt*(s->omega+212*error),6.283185307f);
}
