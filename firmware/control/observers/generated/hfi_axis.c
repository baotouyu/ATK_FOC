/*
 * File: hfi_axis.c
 *
 * MATLAB Coder version            : 25.2
 * C/C++ source code generated on  : 2026-12-09 20:21:13
 */

/* Include Files */
#include "hfi_axis.h"
#include "atan2.h"
#include "hypot.h"
#include "observer_step_data.h"
#include "observer_step_initialize.h"
#include "rt_nonfinite.h"
#include <math.h>

/* Function Definitions */
/*
 * 四列依次为 ±α、±β 的电流斜率(A/s)，输出 [轴角; 相对凸极度]。
 *
 * Arguments    : const float slopes[8]
 *                float amplitude
 *                float y[2]
 * Return Type  : void
 */
void hfi_axis(const float slopes[8], float amplitude, float y[2])
{
  float Y_idx_0;
  float Y_idx_3;
  float a;
  float b;
  if (!isInitialized_observer_step) {
    observer_step_initialize();
  }
  b = 2.0F * amplitude;
  Y_idx_0 = (slopes[0] - slopes[2]) / b;
  Y_idx_3 = (slopes[5] - slopes[7]) / b;
  a = Y_idx_0 - Y_idx_3;
  b = (slopes[1] - slopes[3]) / b + (slopes[4] - slopes[6]) / b;
  y[0] = 0.5F * b_atan2(b, a);
  y[1] = b_hypot(a, b) / fmaxf(1.1920929E-7F, fabsf(Y_idx_0 + Y_idx_3));
}

/*
 * File trailer for hfi_axis.c
 *
 * [EOF]
 */
