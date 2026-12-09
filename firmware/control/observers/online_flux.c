#include "selected.h"
#include <math.h>

static float flux[2];
void selected_reset(void) { flux[0]=.021f; flux[1]=0.f; }

void selected_step(LivePllState *s, const ObserverSample *samples, int direction)
{
    ObserverInterval block = observer_interval(samples);
    float emf[2];
    for (unsigned k=0;k<2;++k) {
        emf[k] = block.net_v[k] - 1.6f*(block.end_i[k]-block.start_i[k]);
        flux[k] += .00025f*emf[k];
        s->emf[k] += .5068088f*(emf[k]-s->emf[k]);
    }
    float radius = sqrtf(flux[0]*flux[0]+flux[1]*flux[1]);
    float scale = 1.f+.03f*(1.f-fminf(3.f,radius/.021f));
    flux[0] *= scale;
    flux[1] *= scale;
    float angle = atan2f(flux[1],flux[0]);
    float delta = remainderf(angle-s->angle,6.28318531f);
    s->omega += .045f*(4000.f*delta-s->omega);
    s->angle = angle;
    float emf_angle = atan2f(-direction*s->emf[0],direction*s->emf[1]);
    s->phase_error = remainderf(emf_angle+atanf(s->omega*.0003683f)-angle,6.28318531f);
}
