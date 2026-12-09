/*
 * File: emf_pll.c
 *
 * MATLAB Coder version            : 25.2
 * C/C++ source code generated on  : 2026-12-09 20:21:13
 */

/* Include Files */
#include "emf_pll.h"
#include "rt_nonfinite.h"
#include "track_emf.h"

/* Variable Definitions */
static bool loop_not_empty;

/* Function Definitions */
/*
 * Arguments    : bool reset
 *                const float v[2]
 *                const float i[2]
 *                float direction
 *                float y[2]
 * Return Type  : void
 */
void emf_pll(bool reset, const float v[2], const float i[2], float direction,
             float y[2])
{
  static float filtered[2];
  static float lastCurrent[2];
  static float loop[2];
  float fv[2];
  float f;
  float f1;
  int b_i;
  if ((!loop_not_empty) || reset) {
    lastCurrent[0] = i[0];
    filtered[0] = 0.0F;
    loop[0] = 0.0F;
    lastCurrent[1] = i[1];
    filtered[1] = 0.0F;
    loop[1] = 0.0F;
    loop_not_empty = true;
  }
  /*  50 us 欧拉电压平衡，L/T = 8 Ω。 */
  f = 0.2F * lastCurrent[0];
  f1 = 8.0F * (i[0] - lastCurrent[0]);
  lastCurrent[0] = i[0];
  filtered[0] += 0.13183F * (((v[0] - f) - f1) - filtered[0]);
  f = 0.2F * lastCurrent[1];
  f1 = 8.0F * (i[1] - lastCurrent[1]);
  lastCurrent[1] = i[1];
  filtered[1] += 0.13183F * (((v[1] - f) - f1) - filtered[1]);
  for (b_i = 0; b_i < 2; b_i++) {
    fv[b_i] = loop[b_i];
  }
  track_emf(fv, filtered, direction, 0.000353677664F, loop);
  y[0] = loop[0];
  y[1] = loop[1];
}

/*
 * Arguments    : void
 * Return Type  : void
 */
void emf_pll_init(void)
{
  loop_not_empty = false;
}

/*
 * File trailer for emf_pll.c
 *
 * [EOF]
 */
