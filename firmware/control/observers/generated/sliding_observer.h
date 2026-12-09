/*
 * File: sliding_observer.h
 *
 * MATLAB Coder version            : 25.2
 * C/C++ source code generated on  : 2026-12-09 20:21:13
 */

#ifndef SLIDING_OBSERVER_H
#define SLIDING_OBSERVER_H

/* Include Files */
#include "rtwtypes.h"
#include <stddef.h>
#include <stdlib.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Function Declarations */
void sliding_observer(bool reset, const float v[2], const float i[2],
                      float direction, float y[2]);

void sliding_observer_init(void);

#ifdef __cplusplus
}
#endif

#endif
/*
 * File trailer for sliding_observer.h
 *
 * [EOF]
 */
