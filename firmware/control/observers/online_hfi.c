#include "selected.h"
#include "generated/hfi_axis.h"
#include <math.h>
#include <string.h>

/* 每个方向保持四个 PWM 周期，避开脉冲边沿附近的采样。 */
static const float pulse[4][3] = {
    {1,-.5f,-.5f},{-1,.5f,.5f},{0,.8660254f,-.8660254f},{0,-.8660254f,.8660254f}
};
static float sums[8], axis, omega;
static float voltage_sums[8];
static unsigned frames, qualified;
static bool seen, valid;
static uint32_t window_seq;

void hfi_reset(void)
{
    memset(sums,0,sizeof sums);
    memset(voltage_sums,0,sizeof voltage_sums);
    frames=qualified=0;
    seen=valid=false;
    axis=omega=0;
}

void hfi_inject(uint32_t seq, float rpm, float bus, float duty[3])
{
    if (rpm>=180.f) { return; }
    const float *v=pulse[(seq>>2)&3u];
    float gain=1.f/bus;
    for (unsigned k=0;k<3;++k) { duty[k]+=v[k]*gain; }
}

bool hfi_estimate(const ObserverSample *p, uint32_t seq, float field, float rpm,
                  ObserverLive *stats, LivePllState *est)
{
    if (rpm>=180.f) {
        hfi_reset();
        return false;
    }
    for (unsigned j=1;j<=LIVE_PLL_STRIDE;++j) {
        unsigned n=seq-LIVE_PLL_STRIDE+j;
        unsigned subframe=(n-1u)&3u;
        unsigned phase=((n-1u)>>2)&3u;
        if (subframe<2 || (!frames && (phase!=0 || subframe!=2))) { continue; }
        const int16_t *a=p[j-1].current_ma, *b=p[j].current_ma;
        int du=b[0]-a[0], dv=b[1]-a[1], dw=b[2]-a[2];
        sums[2*phase]+=(2*du-dv-dw)*(20.f/3.f);
        sums[2*phase+1]+=(dv-dw)*11.547005f;
        float scale=p[j].bus_mv/2100000.f;
        voltage_sums[2*phase]+=(2*p[j].u_minus_v-p[j].w_minus_v)*scale/3.f;
        voltage_sums[2*phase+1]+=-p[j].w_minus_v*scale*.57735027f;
        if (++frames<64) { continue; }
        /* PI 同时调节绕组电压。用实际 CCR 重构的两列激励解 Y·ΔV=Δ(di/dt)。 */
        float va=voltage_sums[0]-voltage_sums[2], vb=voltage_sums[4]-voltage_sums[6];
        float vc=voltage_sums[1]-voltage_sums[3], vd=voltage_sums[5]-voltage_sums[7];
        float det=va*vd-vb*vc;
        float slopes[8]={0}, y[2];
        if (va>8.f && vd>8.f && det>100.f) {
            for (unsigned k=0;k<2;++k) {
                float d1=sums[k]-sums[k+2], d2=sums[k+4]-sums[k+6];
                slopes[k]=(vd*d1-vc*d2)/det;
                slopes[k+4]=(va*d2-vb*d1)/det;
                slopes[k+2]=-slopes[k];
                slopes[k+6]=-slopes[k+4];
            }
        }
        hfi_axis(slopes,1.f,y);
        memset(sums,0,sizeof sums);
        memset(voltage_sums,0,sizeof voltage_sums);
        frames=0;
        stats->hfi_contrast=y[1];
        stats->hfi_axis=y[0];
        ++stats->hfi_windows;
        float trace=(slopes[0]-slopes[2]+slopes[5]-slopes[7])*.5f;
        float asym=fabsf(slopes[1]-slopes[3]-slopes[4]+slopes[6]);
        stats->hfi_trace=trace;
        stats->hfi_asymmetry=asym/fmaxf(1.f,fabsf(trace));
        /* I-F 对齐建立磁极分支，按最近轴连续展开，同时要求实测磁轴随场转动。 */
        float reference=seen ? axis : field;
        float next=reference+remainderf(y[0]-reference,3.14159265f);
        float speed=seen ? remainderf(next-axis,6.28318531f)/.0064f : 0.f;
        omega+=.16f*(speed-omega);
        axis=remainderf(next,6.28318531f);
        window_seq=n;
        seen=true;
        float speed_band=valid ? .60f : .35f;
        bool plausible=y[1]>.10f && y[1]<.55f && trace>1500.f && trace<8000.f &&
                       asym<.25f*trace && rpm>=50.f && rpm<=150.f &&
                       fabsf(remainderf(field-axis,6.28318531f))<.65f &&
                       fabsf(omega-rpm*.20943951f)<rpm*.20943951f*speed_band;
        qualified=plausible ? qualified+1 : 0;
        valid=qualified>=16;
    }
    if (valid) {
        est->angle=remainderf(axis+omega*(.0032f+(seq-window_seq)*.00005f),6.28318531f);
        est->omega=omega;
    }
    return valid;
}
