#include "selected.h"
#include <math.h>

/* 电气状态 θ、ω；测量为归一化反电势方向，在线性化点的切向创新。 */
static float p00, p01, p11;
static bool initialized;
void selected_reset(void)
{
    p00=.1f; p01=0.f; p11=4000.f;
    initialized=false;
}

void selected_step(LivePllState *s, const ObserverSample *samples, int direction)
{
    const float dt=.00025f, r=.0225f;
    ObserverInterval block=observer_interval(samples);
    for (unsigned k=0;k<2;++k) {
        float emf=block.net_v[k]-1.6f*(block.end_i[k]-block.start_i[k]);
        s->emf[k]+=.5068088f*(emf-s->emf[k]);
    }
    float amplitude=sqrtf(s->emf[0]*s->emf[0]+s->emf[1]*s->emf[1]);
    float angle=s->angle+dt*s->omega;
    float a=p00+dt*(2.f*p01+dt*p11)+.000004f, b=p01+dt*p11;
    p11+=.08f;
    p00=a; p01=b;
    s->phase_error=0.f;
    if (amplitude>.12f) {
        /* 观测时刻为低通后的区间中心，预测时作相位延时补偿。 */
        float lag=atanf(s->omega*.0003683f);
        if (!initialized) {
            angle=atan2f(-direction*s->emf[0],direction*s->emf[1])+lag;
            initialized=true;
        }
        float sin_pred=sinf(angle-lag), cos_pred=cosf(angle-lag);
        float x=direction*s->emf[1]/amplitude, y=-direction*s->emf[0]/amplitude;
        float innovation=y*cos_pred-x*sin_pred;
        s->phase_error=atan2f(innovation,x*cos_pred+y*sin_pred);
        float k0=a/(a+r), k1=b/(a+r);
        angle+=k0*innovation;
        s->omega+=k1*innovation;
        p00=r*k0; p01=r*k1; p11-=k1*b;
    }
    s->angle=remainderf(angle,6.28318531f);
}
