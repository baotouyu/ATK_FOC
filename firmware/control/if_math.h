#ifndef ATK_IF_MATH_H
#define ATK_IF_MATH_H

#include <math.h>

/* 与目标 libm 的选择顺序一致，包括单个 NaN 及相等时选取第二个操作数。
 * F407 的 VFP 比较可直接判别无序，避免每次限幅调用两次 __fpclassifyf。 */
static inline float if_minf(float a, float b)
{
    return a < b || isnan(b) ? a : b;
}

static inline float if_maxf(float a, float b)
{
    return a > b || isnan(b) ? a : b;
}

#define fminf(a, b) if_minf((a), (b))
#define fmaxf(a, b) if_maxf((a), (b))

/* 电角度每帧只前进一小步。单圈内的余数就是输入，正数取整可直接用 VFP。
 * 超出这些范围（包括非有限值）仍按 libm 的定义处理。 */
static inline float if_modf(float angle, float period)
{
    return fabsf(angle) < period && isfinite(period) ? angle : fmodf(angle, period);
}

static inline float if_floorf(float value)
{
    return value > 0.0f && value < 2.0f ? (float)(int)value : floorf(value);
}

#define fmodf(a, b) if_modf((a), (b))
#define floorf(a) if_floorf(a)

#endif
