/*
 * File: observer_step.c
 *
 * MATLAB Coder version            : 25.2
 * C/C++ source code generated on  : 2026-12-09 20:21:13
 */

/* Include Files */
#include "observer_step.h"
#include "current_ekf.h"
#include "emf_pll.h"
#include "flux_observer.h"
#include "observer_step_data.h"
#include "observer_step_initialize.h"
#include "rt_nonfinite.h"
#include "sliding_observer.h"

/* Function Definitions */
/*
 * v 表示在上一采样区间施加的 αβ 电压，i 为该区间末电流。
 *  y = [电角度(rad); 电角速度(rad/s)]。direction 为 I-F 期望转向。
 *
 * Arguments    : unsigned char kind
 *                bool reset
 *                const float v[2]
 *                const float i[2]
 *                float direction
 *                float y[2]
 * Return Type  : void
 */
void observer_step(unsigned char kind, bool reset, const float v[2],
                   const float i[2], float direction, float y[2])
{
  if (!isInitialized_observer_step) {
    observer_step_initialize();
  }
  switch (kind) {
  case 1U:
    emf_pll(reset, v, i, direction, y);
    break;
  case 2U:
    sliding_observer(reset, v, i, direction, y);
    break;
  case 3U:
    flux_observer(reset, v, i, y);
    break;
  default:
    current_ekf(reset, v, i, y);
    break;
  }
}

/*
 * File trailer for observer_step.c
 *
 * [EOF]
 */
