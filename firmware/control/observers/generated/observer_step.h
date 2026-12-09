/*
 * File: observer_step.h
 *
 * MATLAB Coder version            : 25.2
 * C/C++ source code generated on  : 2026-12-09 20:21:13
 */

#ifndef OBSERVER_STEP_H
#define OBSERVER_STEP_H

/* Include Files */
#include "rtwtypes.h"
#include <stddef.h>
#include <stdlib.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Function Declarations */
extern void observer_step(unsigned char kind, bool reset, const float v[2],
                          const float i[2], float direction, float y[2]);

#ifdef __cplusplus
}
#endif

#endif
/*
 * File trailer for observer_step.h
 *
 * [EOF]
 */
