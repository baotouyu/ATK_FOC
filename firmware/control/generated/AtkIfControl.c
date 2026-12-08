/*
 * File: AtkIfControl.c
 *
 * Code generated for Simulink model 'AtkIfControl'.
 *
 * Model version                  : 1.21
 * Simulink Coder version         : 25.2 (R2025b) 28-Jul-2025
 * C/C++ source code generated on : Wed Dec  9 00:09:18 2026
 *
 * Target selection: ert.tlc
 * Embedded hardware selection: ARM Compatible->ARM Cortex-M
 * Code generation objectives: Unspecified
 * Validation result: Not run
 */

#include "AtkIfControl.h"
#include <math.h>
#include "rtwtypes.h"
#include <string.h>

/* Block states (default storage) */
DW_AtkIfControl_T AtkIfControl_DW;

/* External inputs (root inport signals with default storage) */
ExtU_AtkIfControl_T AtkIfControl_U;

/* External outputs (root outports fed by signals with default storage) */
ExtY_AtkIfControl_T AtkIfControl_Y;

/* Real-time model */
static RT_MODEL_AtkIfControl_T AtkIfControl_M_;
RT_MODEL_AtkIfControl_T *const AtkIfControl_M = &AtkIfControl_M_;

/* Model step function */
void AtkIfControl_step(void)
{
  int32_T exponent;
  int32_T stage;
  real32_T absx;
  real32_T absxk;
  real32_T alpha;
  real32_T beta;
  real32_T delta;
  real32_T raw_idx_1;
  real32_T scale;
  real32_T t;
  real32_T varargin_1;

  /* Outputs for Atomic SubSystem: '<Root>/AtkIfControl' */
  /* MATLAB Function: '<S1>/IF_Field_Reference' incorporates:
   *  Inport: '<Root>/Ref_rpm'
   */
  stage = 0;
  if ((AtkIfControl_U.Ref_rpm == 0.0F) && (AtkIfControl_DW.speed == 0.0F)) {
    AtkIfControl_DW.current = fmaxf(0.0F, AtkIfControl_DW.current -
      0.00399999972F);
    if (AtkIfControl_DW.current == 0.0F) {
      AtkIfControl_DW.angle = 0.0F;
      AtkIfControl_DW.elapsed = 0.0F;
      AtkIfControl_DW.angleResidual = 0.0F;
      AtkIfControl_DW.speedResidual = 0.0F;
    } else {
      stage = 4;
    }
  } else {
    AtkIfControl_DW.current = fminf(5.5F, AtkIfControl_DW.current +
      0.00399999972F);
    if (AtkIfControl_DW.elapsed < 0.15F) {
      AtkIfControl_DW.elapsed += 5.0E-5F;
      stage = 1;
    } else {
      absx = fabsf(AtkIfControl_U.Ref_rpm);
      if (absx < 2.3509887E-38F) {
        absx = 1.4013E-45F;
      } else {
        frexpf(absx, &exponent);
        absx = ldexpf(1.0F, exponent - 24);
      }

      delta = AtkIfControl_U.Ref_rpm - AtkIfControl_DW.speed;
      if (fabsf(delta) <= absx + 0.199999988F) {
        AtkIfControl_DW.speed = AtkIfControl_U.Ref_rpm;
        AtkIfControl_DW.speedResidual = 0.0F;
      } else {
        if (delta < 0.0F) {
          stage = -1;
        } else {
          stage = (delta > 0.0F);
        }

        delta = (real32_T)stage * 0.199999988F - AtkIfControl_DW.speedResidual;
        absx = AtkIfControl_DW.speed + delta;
        AtkIfControl_DW.speedResidual = (absx - AtkIfControl_DW.speed) - delta;
        AtkIfControl_DW.speed = absx;
      }

      delta = AtkIfControl_DW.speed * 0.104719758F * 2.0F * 5.0E-5F -
        AtkIfControl_DW.angleResidual;
      absx = AtkIfControl_DW.angle + delta;
      AtkIfControl_DW.angleResidual = (absx - AtkIfControl_DW.angle) - delta;
      delta = fabsf(absx / 6.28318548F);
      if (fabsf(delta - floorf(delta + 0.5F)) > 1.1920929E-7F * delta) {
        AtkIfControl_DW.angle = fmodf(absx, 6.28318548F);
      } else {
        AtkIfControl_DW.angle = 0.0F;
      }

      if (AtkIfControl_DW.angle == 0.0F) {
        AtkIfControl_DW.angle = 0.0F;
      } else if (AtkIfControl_DW.angle < 0.0F) {
        AtkIfControl_DW.angle += 6.28318548F;
      }

      if ((AtkIfControl_DW.speed == AtkIfControl_U.Ref_rpm) &&
          (AtkIfControl_U.Ref_rpm != 0.0F)) {
        stage = 3;
      } else if (AtkIfControl_U.Ref_rpm == 0.0F) {
        stage = 4;
      } else {
        stage = 2;
      }
    }
  }

  /* Outport: '<Root>/Startup_Trace' incorporates:
   *  MATLAB Function: '<S1>/IF_Field_Reference'
   */
  AtkIfControl_Y.Startup_Trace[0] = AtkIfControl_DW.speed;
  AtkIfControl_Y.Startup_Trace[1] = AtkIfControl_DW.angle;
  AtkIfControl_Y.Startup_Trace[2] = (real32_T)stage;
  AtkIfControl_Y.Startup_Trace[3] = AtkIfControl_DW.current;

  /* MATLAB Function: '<S1>/Clarke_Park' incorporates:
   *  Inport: '<Root>/Current_abc_A'
   *  MATLAB Function: '<S1>/IF_Field_Reference'
   */
  alpha = ((2.0F * AtkIfControl_U.Current_abc_A[0] -
            AtkIfControl_U.Current_abc_A[1]) - AtkIfControl_U.Current_abc_A[2]) /
    3.0F;
  beta = (AtkIfControl_U.Current_abc_A[1] - AtkIfControl_U.Current_abc_A[2]) /
    1.73205078F;
  absx = cosf(AtkIfControl_DW.angle);
  delta = sinf(AtkIfControl_DW.angle);
  AtkIfControl_Y.Idq_A[0] = absx * alpha + delta * beta;
  AtkIfControl_Y.Idq_A[1] = -delta * alpha + absx * beta;

  /* MATLAB Function: '<S1>/DQ_Current_PI' incorporates:
   *  Constant: '<S1>/IF_Zero'
   *  Inport: '<Root>/Vdc_V'
   *  MATLAB Function: '<S1>/IF_Field_Reference'
   */
  if (AtkIfControl_DW.current == 0.0F) {
    AtkIfControl_DW.integral[0] = 0.0F;
    scale = 0.0F;
    AtkIfControl_DW.integral[1] = 0.0F;
    absxk = 0.0F;
  } else {
    alpha = AtkIfControl_DW.current - AtkIfControl_Y.Idq_A[0];
    beta = 1.2F * alpha + AtkIfControl_DW.integral[0];
    raw_idx_1 = (0.0F - AtkIfControl_Y.Idq_A[1]) * 1.2F +
      AtkIfControl_DW.integral[1];
    scale = 1.29246971E-26F;
    absxk = fabsf(beta);
    if (absxk > 1.29246971E-26F) {
      varargin_1 = 1.0F;
      scale = absxk;
    } else {
      t = absxk / 1.29246971E-26F;
      varargin_1 = t * t;
    }

    absxk = fabsf(raw_idx_1);
    if (absxk > scale) {
      t = scale / absxk;
      varargin_1 = varargin_1 * t * t + 1.0F;
      scale = absxk;
    } else {
      t = absxk / scale;
      varargin_1 += t * t;
    }

    t = fminf(1.0F, fmaxf(0.0F, AtkIfControl_U.Vdc_V) / 1.73205078F / fmaxf
              (scale * sqrtf(varargin_1), 1.0E-12F));
    absxk = beta * t;
    scale = absxk;
    AtkIfControl_DW.integral[0] += ((absxk - beta) / 1.2F + alpha) * 0.03F;
    absxk = raw_idx_1 * t;
    AtkIfControl_DW.integral[1] += ((absxk - raw_idx_1) / 1.2F + (0.0F -
      AtkIfControl_Y.Idq_A[1])) * 0.03F;
  }

  /* End of MATLAB Function: '<S1>/DQ_Current_PI' */

  /* MATLAB Function: '<S1>/Inverse_Park_SVPWM' incorporates:
   *  Inport: '<Root>/Vdc_V'
   */
  alpha = absx * scale - delta * absxk;
  AtkIfControl_Y.Duty_abc[0] = alpha;
  alpha = -alpha / 2.0F;
  absx = (delta * scale + absx * absxk) * 1.73205078F / 2.0F;
  AtkIfControl_Y.Duty_abc[1] = absx + alpha;
  AtkIfControl_Y.Duty_abc[2] = alpha - absx;
  absx = AtkIfControl_Y.Duty_abc[0];
  delta = AtkIfControl_Y.Duty_abc[0];
  if (AtkIfControl_Y.Duty_abc[0] < AtkIfControl_Y.Duty_abc[1]) {
    absx = AtkIfControl_Y.Duty_abc[1];
  }

  if (AtkIfControl_Y.Duty_abc[0] > AtkIfControl_Y.Duty_abc[1]) {
    delta = AtkIfControl_Y.Duty_abc[1];
  }

  if (absx < AtkIfControl_Y.Duty_abc[2]) {
    absx = AtkIfControl_Y.Duty_abc[2];
  }

  if (delta > AtkIfControl_Y.Duty_abc[2]) {
    delta = AtkIfControl_Y.Duty_abc[2];
  }

  absx = -(absx + delta) / 2.0F;
  if (AtkIfControl_U.Vdc_V > 0.0F) {
    AtkIfControl_Y.Duty_abc[0] = (AtkIfControl_Y.Duty_abc[0] + absx) /
      AtkIfControl_U.Vdc_V + 0.5F;
    AtkIfControl_Y.Duty_abc[0] = fminf(1.0F, fmaxf(0.0F,
      AtkIfControl_Y.Duty_abc[0]));
    AtkIfControl_Y.Duty_abc[1] = (AtkIfControl_Y.Duty_abc[1] + absx) /
      AtkIfControl_U.Vdc_V + 0.5F;
    AtkIfControl_Y.Duty_abc[1] = fminf(1.0F, fmaxf(0.0F,
      AtkIfControl_Y.Duty_abc[1]));
    AtkIfControl_Y.Duty_abc[2] = (AtkIfControl_Y.Duty_abc[2] + absx) /
      AtkIfControl_U.Vdc_V + 0.5F;
    AtkIfControl_Y.Duty_abc[2] = fminf(1.0F, fmaxf(0.0F,
      AtkIfControl_Y.Duty_abc[2]));
  } else {
    /* Outport: '<Root>/Duty_abc' */
    AtkIfControl_Y.Duty_abc[0] = 0.5F;
    AtkIfControl_Y.Duty_abc[1] = 0.5F;
    AtkIfControl_Y.Duty_abc[2] = 0.5F;
  }

  /* End of MATLAB Function: '<S1>/Inverse_Park_SVPWM' */
  /* End of Outputs for SubSystem: '<Root>/AtkIfControl' */
}

/* Model initialize function */
void AtkIfControl_initialize(void)
{
  /* Registration code */

  /* initialize error status */
  rtmSetErrorStatus(AtkIfControl_M, (NULL));

  /* states (dwork) */
  (void) memset((void *)&AtkIfControl_DW, 0,
                sizeof(DW_AtkIfControl_T));

  /* external inputs */
  (void)memset(&AtkIfControl_U, 0, sizeof(ExtU_AtkIfControl_T));

  /* external outputs */
  (void)memset(&AtkIfControl_Y, 0, sizeof(ExtY_AtkIfControl_T));

  /* SystemInitialize for Atomic SubSystem: '<Root>/AtkIfControl' */
  /* SystemInitialize for MATLAB Function: '<S1>/IF_Field_Reference' */
  AtkIfControl_DW.angleResidual = 0.0F;
  AtkIfControl_DW.speedResidual = 0.0F;
  AtkIfControl_DW.angle = 0.0F;
  AtkIfControl_DW.speed = 0.0F;
  AtkIfControl_DW.current = 0.0F;
  AtkIfControl_DW.elapsed = 0.0F;

  /* SystemInitialize for MATLAB Function: '<S1>/DQ_Current_PI' */
  AtkIfControl_DW.integral[0] = 0.0F;
  AtkIfControl_DW.integral[1] = 0.0F;

  /* End of SystemInitialize for SubSystem: '<Root>/AtkIfControl' */
}

/* Model terminate function */
void AtkIfControl_terminate(void)
{
  /* (no terminate code required) */
}

/*
 * File trailer for generated code.
 *
 * [EOF]
 */
