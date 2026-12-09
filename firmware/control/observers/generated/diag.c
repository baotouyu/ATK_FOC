/*
 * File: diag.c
 *
 * MATLAB Coder version            : 25.2
 * C/C++ source code generated on  : 2026-12-09 20:21:13
 */

/* Include Files */
#include "diag.h"
#include "rt_nonfinite.h"
#include <string.h>

/* Function Definitions */
/*
 * Arguments    : const float v[4]
 *                float d[16]
 * Return Type  : void
 */
void diag(const float v[4], float d[16])
{
  memset(&d[0], 0, 16U * sizeof(float));
  d[0] = v[0];
  d[5] = v[1];
  d[10] = v[2];
  d[15] = v[3];
}

/*
 * File trailer for diag.c
 *
 * [EOF]
 */
