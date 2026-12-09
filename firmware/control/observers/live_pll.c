#include "live_pll.h"
#include <math.h>

ObserverInterval observer_interval(const ObserverSample *p)
{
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
    const float scale = 1.0f/(2100000.0f*LIVE_PLL_STRIDE);
    return (ObserverInterval){
        {(2*volt_uv-volt_wv)*scale/3 - .2f*sum_alpha/(3000*LIVE_PLL_STRIDE),
         -volt_wv*scale*.57735027f - .2f*sum_beta*.00057735027f/LIVE_PLL_STRIDE},
        {(2*start[0]-start[1]-start[2])/3000.f,(start[1]-start[2])*.00057735027f},
        {(2*end[0]-end[1]-end[2])/3000.f,(end[1]-end[2])*.00057735027f}};
}

void track_emf_vector(LivePllState *s, const float emf[2], int direction, float lag)
{
    const float dt = .00025f;
    const float alpha = .5068088f;
    for (unsigned k=0;k<2;++k) { s->emf[k] += alpha*(emf[k]-s->emf[k]); }
    float error=0;
    if (s->emf[0]*s->emf[0]+s->emf[1]*s->emf[1]>.12f*.12f) {
        float target=atan2f(-direction*s->emf[0],direction*s->emf[1])+atanf(s->omega*lag);
        error=remainderf(target-s->angle,6.283185307f);
        s->omega=fmaxf(-900,fminf(900,s->omega+dt*22500*error));
    }
    s->phase_error=error;
    s->angle=remainderf(s->angle+dt*(s->omega+212*error),6.283185307f);
}

void live_pll_step(LivePllState *s, const ObserverSample *p, int direction)
{
    ObserverInterval interval = observer_interval(p);
    float emf[2];
    for (unsigned k=0;k<2;++k) {
        emf[k] = interval.net_v[k] - 1.6f*(interval.end_i[k]-interval.start_i[k]);
    }
    track_emf_vector(s,emf,direction,.0003683f);
}
