/*
 * File: hypot.c
 *
 * MATLAB Coder version            : 25.2
 * C/C++ source code generated on  : 2026-12-09 20:21:13
 */

/* Include Files */
#include "hypot.h"
#include "rt_nonfinite.h"
#include "rt_nonfinite.h"
#include <math.h>

/* Function Definitions */
/*
 * Arguments    : float x
 *                float y
 * Return Type  : float
 */
float b_hypot(float x, float y)
{
  float b;
  float r;
  r = fabsf(x);
  b = fabsf(y);
  if (r < b) {
    r /= b;
    r = b * sqrtf(r * r + 1.0F);
  } else if (r > b) {
    b /= r;
    r *= sqrtf(b * b + 1.0F);
  } else if (rtIsNaNF(b)) {
    r = rtNaNF;
  } else {
    r *= 1.41421354F;
  }
  return r;
}

/*
 * File trailer for hypot.c
 *
 * [EOF]
 */
