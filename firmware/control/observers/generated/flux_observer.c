/*
 * File: flux_observer.c
 *
 * MATLAB Coder version            : 25.2
 * C/C++ source code generated on  : 2026-12-09 20:21:13
 */

/* Include Files */
#include "flux_observer.h"
#include "atan2.h"
#include "norm.h"
#include "rt_nonfinite.h"
#include <math.h>

/* Variable Definitions */
static bool omega_not_empty;

/* Function Definitions */
/*
 * Arguments    : bool reset
 *                const float v[2]
 *                const float i[2]
 *                float y[2]
 * Return Type  : void
 */
void flux_observer(bool reset, const float v[2], const float i[2], float y[2])
{
  static float lastI[2];
  static float stator[2];
  static float omega;
  static float previous;
  float rotor[2];
  float angle;
  float delta;
  if ((!omega_not_empty) || reset) {
    previous = 0.0F;
    omega = 0.0F;
    omega_not_empty = true;
    stator[0] = 0.0004F * i[0] + 0.021F;
    lastI[0] = i[0];
    stator[1] = 0.0004F * i[1];
    lastI[1] = i[1];
  }
  /*  积分定子磁链，按永磁磁链幅值施加径向校正。 */
  delta = stator[0] + 5.0E-5F * (v[0] - 0.2F * lastI[0]);
  stator[0] = delta;
  lastI[0] = i[0];
  rotor[0] = delta - 0.0004F * i[0];
  delta = stator[1] + 5.0E-5F * (v[1] - 0.2F * lastI[1]);
  stator[1] = delta;
  lastI[1] = i[1];
  rotor[1] = delta - 0.0004F * i[1];
  delta = 0.006F * (1.0F - fminf(3.0F, b_norm(rotor) / 0.021F));
  stator[0] += delta * rotor[0];
  stator[1] += delta * rotor[1];
  angle = b_atan2(rotor[1], rotor[0]);
  delta = angle - previous;
  omega += 0.025F * (b_atan2(sinf(delta), cosf(delta)) * 20000.0F - omega);
  previous = angle;
  y[0] = angle;
  y[1] = omega;
}

/*
 * Arguments    : void
 * Return Type  : void
 */
void flux_observer_init(void)
{
  omega_not_empty = false;
}

/*
 * File trailer for flux_observer.c
 *
 * [EOF]
 */
