#ifndef ATK_IF_MATH_H
#define ATK_IF_MATH_H

#include <math.h>
#include <stdint.h>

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
    if (period > 0 && angle >= period && angle < period + period) { return angle - period; }
    return fabsf(angle) < period && isfinite(period) ? angle : fmodf(angle, period);
}

static inline float if_floorf(float value)
{
    return value > 0.0f && value < 2.0f ? (float)(int)value : floorf(value);
}

#define fmodf(a, b) if_modf((a), (b))
#define floorf(a) if_floorf(a)

/* 生成器用 frexp/ldexp 计算速度给定的一个 ULP。对 binary32 正规数
 * 直接拆指数，特殊值、次正规数及其它 ldexp 组合仍交由 libm。 */
static inline float if_frexpf(float value, int *exponent)
{
    union { float f; uint32_t bits; } number = { .f = value };
    unsigned e = (number.bits >> 23) & 255u;
    if (e == 0 || e == 255) { return frexpf(value, exponent); }
    *exponent = (int)e - 126;
    number.bits = (number.bits & 0x807fffffu) | (126u << 23);
    return number.f;
}

static inline float if_ldexpf(float value, int exponent)
{
    if (value == 1.0f && exponent >= -126 && exponent <= 127) {
        union { uint32_t bits; float f; } power = { .bits = (uint32_t)(exponent + 127) << 23 };
        return power.f;
    }
    return ldexpf(value, exponent);
}

#define frexpf(x, e) if_frexpf((x), (e))
#define ldexpf(x, e) if_ldexpf((x), (e))

/* 已归一化的电角度缩至 ±π/4。两个三角函数共用象限和多项式，
 * 避免实时路径内 libm 的两次通用归约，特殊输入仍使用 libm。 */
static inline float if_trig(float x, unsigned cosine)
{
    if (!(x>=0.f && x<=6.283186f)) { return cosine ? cosf(x) : sinf(x); }
    unsigned n=(unsigned)(x*.63661977237f+.5f);
    float r=(x-n*1.5703125f)-n*.00048382679489662f;
    float z=r*r;
    unsigned quadrant=(n+cosine)&3u;
    float value;
    if (quadrant&1u) {
        value=1.f+z*(-.5f+z*(.0416666418f+z*(-.0013888378f+z*.0000247609f)));
    } else {
        value=r+r*z*(-.16666667f+z*(.008333333f+z*(-.0001984127f+z*.00000275573f)));
    }
    return quadrant>=2u ? -value : value;
}
#define cosf(x) if_trig((x),1)
#define sinf(x) if_trig((x),0)

#endif
