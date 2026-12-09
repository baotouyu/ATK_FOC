/*
 * File: observer_step_initialize.c
 *
 * MATLAB Coder version            : 25.2
 * C/C++ source code generated on  : 2026-12-09 20:21:13
 */

/* Include Files */
#include "observer_step_initialize.h"
#include "current_ekf.h"
#include "emf_pll.h"
#include "flux_observer.h"
#include "observer_step_data.h"
#include "rt_nonfinite.h"
#include "sliding_observer.h"

/* Function Definitions */
/*
 * Arguments    : void
 * Return Type  : void
 */
void observer_step_initialize(void)
{
  emf_pll_init();
  sliding_observer_init();
  flux_observer_init();
  current_ekf_init();
  isInitialized_observer_step = true;
}

/*
 * File trailer for observer_step_initialize.c
 *
 * [EOF]
 */
