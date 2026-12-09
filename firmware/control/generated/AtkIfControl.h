/*
 * File: AtkIfControl.h
 *
 * Code generated for Simulink model 'AtkIfControl'.
 *
 * Model version                  : 1.21
 * Simulink Coder version         : 25.2 (R2025b) 28-Jul-2025
 * C/C++ source code generated on : Wed Dec  9 18:41:04 2026
 *
 * Target selection: ert.tlc
 * Embedded hardware selection: ARM Compatible->ARM Cortex-M
 * Code generation objectives: Unspecified
 * Validation result: Not run
 */

#ifndef AtkIfControl_h_
#define AtkIfControl_h_
#ifndef AtkIfControl_COMMON_INCLUDES_
#define AtkIfControl_COMMON_INCLUDES_
#include "rtwtypes.h"
#endif                                 /* AtkIfControl_COMMON_INCLUDES_ */

#include "AtkIfControl_types.h"
#include <stddef.h>
#include <string.h>

/* Macros for accessing real-time model data structure */
#ifndef rtmGetErrorStatus
#define rtmGetErrorStatus(rtm)         ((rtm)->errorStatus)
#endif

#ifndef rtmSetErrorStatus
#define rtmSetErrorStatus(rtm, val)    ((rtm)->errorStatus = (val))
#endif

/* Block states (default storage) for system '<Root>' */
typedef struct {
  real32_T angle;                      /* '<S1>/IF_Field_Reference' */
  real32_T speed;                      /* '<S1>/IF_Field_Reference' */
  real32_T current;                    /* '<S1>/IF_Field_Reference' */
  real32_T elapsed;                    /* '<S1>/IF_Field_Reference' */
  real32_T angleResidual;              /* '<S1>/IF_Field_Reference' */
  real32_T speedResidual;              /* '<S1>/IF_Field_Reference' */
  real32_T integral[2];                /* '<S1>/DQ_Current_PI' */
} DW_AtkIfControl_T;

/* External inputs (root inport signals with default storage) */
typedef struct {
  real32_T Ref_rpm;                    /* '<Root>/Ref_rpm' */
  real32_T Current_abc_A[3];           /* '<Root>/Current_abc_A' */
  real32_T Vdc_V;                      /* '<Root>/Vdc_V' */
} ExtU_AtkIfControl_T;

/* External outputs (root outports fed by signals with default storage) */
typedef struct {
  real32_T Duty_abc[3];                /* '<Root>/Duty_abc' */
  real32_T Idq_A[2];                   /* '<Root>/Idq_A' */
  real32_T Startup_Trace[4];           /* '<Root>/Startup_Trace' */
} ExtY_AtkIfControl_T;

/* Real-time Model Data Structure */
struct tag_RTM_AtkIfControl_T {
  const char_T * volatile errorStatus;
};

/* Block states (default storage) */
extern DW_AtkIfControl_T AtkIfControl_DW;

/* External inputs (root inport signals with default storage) */
extern ExtU_AtkIfControl_T AtkIfControl_U;

/* External outputs (root outports fed by signals with default storage) */
extern ExtY_AtkIfControl_T AtkIfControl_Y;

/* Model entry point functions */
extern void AtkIfControl_initialize(void);
extern void AtkIfControl_step(void);
extern void AtkIfControl_terminate(void);

/* Real-time Model object */
extern RT_MODEL_AtkIfControl_T *const AtkIfControl_M;

/*-
 * The generated code includes comments that allow you to trace directly
 * back to the appropriate location in the model.  The basic format
 * is <system>/block_name, where system is the system number (uniquely
 * assigned by Simulink) and block_name is the name of the block.
 *
 * Note that this particular code originates from a subsystem build,
 * and has its own system numbers different from the parent model.
 * Refer to the system hierarchy for this subsystem below, and use the
 * MATLAB hilite_system command to trace the generated code back
 * to the parent model.  For example,
 *
 * hilite_system('AtkIfDeploy/AtkIfControl')    - opens subsystem AtkIfDeploy/AtkIfControl
 * hilite_system('AtkIfDeploy/AtkIfControl/Kp') - opens and selects block Kp
 *
 * Here is the system hierarchy for this model
 *
 * '<Root>' : 'AtkIfDeploy'
 * '<S1>'   : 'AtkIfDeploy/AtkIfControl'
 * '<S2>'   : 'AtkIfDeploy/AtkIfControl/Clarke_Park'
 * '<S3>'   : 'AtkIfDeploy/AtkIfControl/DQ_Current_PI'
 * '<S4>'   : 'AtkIfDeploy/AtkIfControl/IF_Field_Reference'
 * '<S5>'   : 'AtkIfDeploy/AtkIfControl/Inverse_Park_SVPWM'
 */
#endif                                 /* AtkIfControl_h_ */

/*
 * File trailer for generated code.
 *
 * [EOF]
 */
