/*
 * File: track_emf.c
 *
 * MATLAB Coder version            : 25.2
 * C/C++ source code generated on  : 2026-12-09 20:21:13
 */

/* Include Files */
#include "track_emf.h"
#include "atan2.h"
#include "rt_nonfinite.h"
#include <math.h>

/* Function Definitions */
/*
 * Arguments    : const float state[2]
 *                const float e[2]
 *                float direction
 *                float lag
 *                float y[2]
 * Return Type  : void
 */
void track_emf(const float state[2], const float e[2], float direction,
               float lag, float y[2])
{
  float diff;
  float omega;
  /*  归一化相位鉴别，低反电势时停止积分。二阶 PLL，自然频率 150 rad/s。 */
  omega = state[1];
  if ((e[0] * e[0] + e[1] * e[1] > 0.0144F) && (direction != 0.0F)) {
    diff =
        (b_atan2(-direction * e[0], direction * e[1]) + atanf(state[1] * lag)) -
        state[0];
    diff = b_atan2(sinf(diff), cosf(diff));
    omega = fmaxf(-900.0F, fminf(900.0F, state[1] + 1.125F * diff));
    diff = state[0] + 5.0E-5F * (omega + 212.0F * diff);
  } else {
    diff = state[0] + 5.0E-5F * state[1];
  }
  y[0] = b_atan2(sinf(diff), cosf(diff));
  y[1] = omega;
}

/*
 * File trailer for track_emf.c
 *
 * [EOF]
 */
