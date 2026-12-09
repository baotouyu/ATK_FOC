/*
 * File: sliding_observer.c
 *
 * MATLAB Coder version            : 25.2
 * C/C++ source code generated on  : 2026-12-09 20:21:13
 */

/* Include Files */
#include "sliding_observer.h"
#include "rt_nonfinite.h"
#include "track_emf.h"
#include <math.h>

/* Variable Definitions */
static bool b_loop_not_empty;

/* Function Definitions */
/*
 * Arguments    : bool reset
 *                const float v[2]
 *                const float i[2]
 *                float direction
 *                float y[2]
 * Return Type  : void
 */
void sliding_observer(bool reset, const float v[2], const float i[2],
                      float direction, float y[2])
{
  static float filtered[2];
  static float injection[2];
  static float loop[2];
  static float predicted[2];
  float fv[2];
  float f;
  int b_i;
  if ((!b_loop_not_empty) || reset) {
    predicted[0] = i[0];
    injection[0] = 0.0F;
    filtered[0] = 0.0F;
    loop[0] = 0.0F;
    predicted[1] = i[1];
    injection[1] = 0.0F;
    filtered[1] = 0.0F;
    loop[1] = 0.0F;
    b_loop_not_empty = true;
  }
  /*  上一帧的等效控制驱动电流预测，本帧创新生成下一帧的滑模项。 */
  f = predicted[0] + 0.125F * ((v[0] - 0.2F * predicted[0]) - injection[0]);
  predicted[0] = f;
  f = 18.0F * fmaxf(-1.0F, fminf(1.0F, (f - i[0]) / 3.0F));
  injection[0] = f;
  filtered[0] += 0.13183F * (f - filtered[0]);
  f = predicted[1] + 0.125F * ((v[1] - 0.2F * predicted[1]) - injection[1]);
  predicted[1] = f;
  f = 18.0F * fmaxf(-1.0F, fminf(1.0F, (f - i[1]) / 3.0F));
  injection[1] = f;
  filtered[1] += 0.13183F * (f - filtered[1]);
  for (b_i = 0; b_i < 2; b_i++) {
    fv[b_i] = loop[b_i];
  }
  track_emf(fv, filtered, direction, 0.000418193784F, loop);
  y[0] = loop[0];
  y[1] = loop[1];
}

/*
 * Arguments    : void
 * Return Type  : void
 */
void sliding_observer_init(void)
{
  b_loop_not_empty = false;
}

/*
 * File trailer for sliding_observer.c
 *
 * [EOF]
 */
