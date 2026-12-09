/*
 * File: emf_pll.h
 *
 * MATLAB Coder version            : 25.2
 * C/C++ source code generated on  : 2026-12-09 20:21:13
 */

#ifndef EMF_PLL_H
#define EMF_PLL_H

/* Include Files */
#include "rtwtypes.h"
#include <stddef.h>
#include <stdlib.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Function Declarations */
void emf_pll(bool reset, const float v[2], const float i[2], float direction,
             float y[2]);

void emf_pll_init(void);

#ifdef __cplusplus
}
#endif

#endif
/*
 * File trailer for emf_pll.h
 *
 * [EOF]
 */
