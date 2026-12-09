/*
 * File: flux_observer.h
 *
 * MATLAB Coder version            : 25.2
 * C/C++ source code generated on  : 2026-12-09 20:21:13
 */

#ifndef FLUX_OBSERVER_H
#define FLUX_OBSERVER_H

/* Include Files */
#include "rtwtypes.h"
#include <stddef.h>
#include <stdlib.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Function Declarations */
void flux_observer(bool reset, const float v[2], const float i[2], float y[2]);

void flux_observer_init(void);

#ifdef __cplusplus
}
#endif

#endif
/*
 * File trailer for flux_observer.h
 *
 * [EOF]
 */
