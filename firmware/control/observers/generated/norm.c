/*
 * File: norm.c
 *
 * MATLAB Coder version            : 25.2
 * C/C++ source code generated on  : 2026-12-09 20:21:13
 */

/* Include Files */
#include "norm.h"
#include "rt_nonfinite.h"
#include <math.h>

/* Function Definitions */
/*
 * Arguments    : const float x[2]
 * Return Type  : float
 */
float b_norm(const float x[2])
{
  float absxk;
  float scale;
  float t;
  float y;
  scale = 1.29246971E-26F;
  absxk = fabsf(x[0]);
  if (absxk > 1.29246971E-26F) {
    y = 1.0F;
    scale = absxk;
  } else {
    t = absxk / 1.29246971E-26F;
    y = t * t;
  }
  absxk = fabsf(x[1]);
  if (absxk > scale) {
    t = scale / absxk;
    y = y * t * t + 1.0F;
    scale = absxk;
  } else {
    t = absxk / scale;
    y += t * t;
  }
  return scale * sqrtf(y);
}

/*
 * File trailer for norm.c
 *
 * [EOF]
 */
