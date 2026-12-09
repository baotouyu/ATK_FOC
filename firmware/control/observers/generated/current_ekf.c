/*
 * File: current_ekf.c
 *
 * MATLAB Coder version            : 25.2
 * C/C++ source code generated on  : 2026-12-09 20:21:13
 */

/* Include Files */
#include "current_ekf.h"
#include "atan2.h"
#include "diag.h"
#include "rt_nonfinite.h"
#include <math.h>
#include <string.h>

/* Variable Definitions */
static bool P_not_empty;

/* Function Definitions */
/*
 * Arguments    : bool reset
 *                const float v[2]
 *                const float i[2]
 *                float y[2]
 * Return Type  : void
 */
void current_ekf(bool reset, const float v[2], const float i[2], float y[2])
{
  static const float fv[4] = {0.01F, 0.01F, 1.0F, 400.0F};
  static const float fv1[4] = {0.0001F, 0.0001F, 1.0E-8F, 0.08F};
  static float P[16];
  static float x[4];
  static const signed char A[16] = {1, 0, 0, 0, 0, 1, 0, 0,
                                    0, 0, 1, 0, 0, 0, 0, 1};
  static const signed char iv[8] = {1, 0, 0, 0, 0, 1, 0, 0};
  float F[16];
  float K[16];
  float b_F[16];
  float b_K[8];
  float S_idx_0;
  float S_idx_1;
  float S_idx_2;
  float S_idx_3;
  float a;
  float a_idx_0;
  float a_idx_1;
  float c;
  float s;
  int F_tmp;
  int P_tmp;
  int b_i;
  int i1;
  if ((!P_not_empty) || reset) {
    x[0] = i[0];
    x[1] = i[1];
    x[2] = 0.0F;
    x[3] = 0.0F;
    diag(fv, P);
    P_not_empty = true;
  }
  /*  状态 [iα iβ θe ωe]。正弦反电势模型，机械加速度视为过程扰动。 */
  s = sinf(x[2]);
  c = cosf(x[2]);
  a = 0.021F * x[3];
  x[0] += 0.125F * ((v[0] - 0.2F * x[0]) - a * -s);
  x[1] += 0.125F * ((v[1] - 0.2F * x[1]) - a * c);
  x[2] += 5.0E-5F * x[3];
  for (b_i = 0; b_i < 16; b_i++) {
    F[b_i] = A[b_i];
  }
  F[0] = 0.975F;
  F[5] = 0.975F;
  a = 0.002625F * x[3];
  F[8] = a * c;
  F[9] = a * s;
  F[12] = 0.002625F * s;
  F[13] = 0.002625F * -c;
  F[14] = 5.0E-5F;
  diag(fv1, K);
  memset(&b_F[0], 0, sizeof(float) << 4);
  for (b_i = 0; b_i < 4; b_i++) {
    P_tmp = b_i << 2;
    for (i1 = 0; i1 < 4; i1++) {
      a = P[i1 + P_tmp];
      F_tmp = i1 << 2;
      b_F[P_tmp] += F[F_tmp] * a;
      b_F[P_tmp + 1] += F[F_tmp + 1] * a;
      b_F[P_tmp + 2] += F[F_tmp + 2] * a;
      b_F[P_tmp + 3] += F[F_tmp + 3] * a;
    }
  }
  for (b_i = 0; b_i < 4; b_i++) {
    a = b_F[b_i];
    s = b_F[b_i + 4];
    c = b_F[b_i + 8];
    S_idx_0 = b_F[b_i + 12];
    for (i1 = 0; i1 < 4; i1++) {
      P_tmp = b_i + (i1 << 2);
      P[P_tmp] = (((a * F[i1] + s * F[i1 + 4]) + c * F[i1 + 8]) +
                  S_idx_0 * F[i1 + 12]) +
                 K[P_tmp];
    }
  }
  /*  两个测量量的对称创新矩阵，显式解 2×2。 */
  c = (P[0] + 0.0025F) * (P[5] + 0.0025F) - P[1] * P[4];
  S_idx_0 = P[5] + 0.0025F;
  S_idx_2 = -P[4];
  S_idx_1 = -P[1];
  S_idx_3 = P[0] + 0.0025F;
  a_idx_0 = i[0] - x[0];
  a_idx_1 = i[1] - x[1];
  for (b_i = 0; b_i < 4; b_i++) {
    float f;
    a = P[b_i + 4];
    s = P[b_i];
    f = (s * S_idx_0 + a * S_idx_1) / c;
    b_K[b_i] = f;
    a = (s * S_idx_2 + a * S_idx_3) / c;
    b_K[b_i + 4] = a;
    x[b_i] += f * a_idx_0 + a * a_idx_1;
  }
  x[2] = b_atan2(sinf(x[2]), cosf(x[2]));
  for (b_i = 0; b_i < 16; b_i++) {
    F[b_i] = A[b_i];
  }
  for (b_i = 0; b_i < 2; b_i++) {
    P_tmp = b_i << 2;
    F[P_tmp] = (float)iv[P_tmp] - b_K[P_tmp];
    F[P_tmp + 1] = (float)iv[P_tmp + 1] - b_K[P_tmp + 1];
    F[P_tmp + 2] = (float)iv[P_tmp + 2] - b_K[P_tmp + 2];
    F[P_tmp + 3] = (float)iv[P_tmp + 3] - b_K[P_tmp + 3];
  }
  memset(&b_F[0], 0, sizeof(float) << 4);
  memset(&K[0], 0, sizeof(float) << 4);
  for (i1 = 0; i1 < 4; i1++) {
    P_tmp = i1 << 2;
    for (b_i = 0; b_i < 4; b_i++) {
      a = P[b_i + P_tmp];
      F_tmp = b_i << 2;
      b_F[P_tmp] += F[F_tmp] * a;
      b_F[P_tmp + 1] += F[F_tmp + 1] * a;
      b_F[P_tmp + 2] += F[F_tmp + 2] * a;
      b_F[P_tmp + 3] += F[F_tmp + 3] * a;
    }
    P_tmp = i1 << 2;
    for (b_i = 0; b_i < 2; b_i++) {
      F_tmp = b_i << 2;
      a = b_K[i1 + F_tmp];
      K[P_tmp] += b_K[F_tmp] * a;
      K[P_tmp + 1] += b_K[F_tmp + 1] * a;
      K[P_tmp + 2] += b_K[F_tmp + 2] * a;
      K[P_tmp + 3] += b_K[F_tmp + 3] * a;
    }
  }
  for (b_i = 0; b_i < 4; b_i++) {
    a = b_F[b_i];
    s = b_F[b_i + 4];
    c = b_F[b_i + 8];
    S_idx_0 = b_F[b_i + 12];
    for (i1 = 0; i1 < 4; i1++) {
      P_tmp = b_i + (i1 << 2);
      P[P_tmp] = (((a * F[i1] + s * F[i1 + 4]) + c * F[i1 + 8]) +
                  S_idx_0 * F[i1 + 12]) +
                 0.0025F * K[P_tmp];
    }
  }
  for (b_i = 0; b_i < 4; b_i++) {
    P_tmp = b_i << 2;
    K[P_tmp] = (P[P_tmp] + P[b_i]) * 0.5F;
    K[P_tmp + 1] = (P[P_tmp + 1] + P[b_i + 4]) * 0.5F;
    K[P_tmp + 2] = (P[P_tmp + 2] + P[b_i + 8]) * 0.5F;
    K[P_tmp + 3] = (P[P_tmp + 3] + P[b_i + 12]) * 0.5F;
  }
  memcpy(&P[0], &K[0], 16U * sizeof(float));
  y[0] = x[2];
  y[1] = x[3];
}

/*
 * Arguments    : void
 * Return Type  : void
 */
void current_ekf_init(void)
{
  P_not_empty = false;
}

/*
 * File trailer for current_ekf.c
 *
 * [EOF]
 */
