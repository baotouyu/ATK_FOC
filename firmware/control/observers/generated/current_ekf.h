/*
 * File: current_ekf.h
 *
 * MATLAB Coder version            : 25.2
 * C/C++ source code generated on  : 2026-12-09 20:21:13
 */

#ifndef CURRENT_EKF_H
#define CURRENT_EKF_H

/* Include Files */
#include "rtwtypes.h"
#include <stddef.h>
#include <stdlib.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Function Declarations */
void current_ekf(bool reset, const float v[2], const float i[2], float y[2]);

void current_ekf_init(void);

#ifdef __cplusplus
}
#endif

#endif
/*
 * File trailer for current_ekf.h
 *
 * [EOF]
 */
