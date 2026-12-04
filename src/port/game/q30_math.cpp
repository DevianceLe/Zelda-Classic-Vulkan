// Upstream 3.0's deterministic math for 2.55/3.0 quests (q30_math.h): its base/zc_math.cpp in MathsMode::New.
// Angles become integer turns (2^24 a circle), a Q30 quarter-wave table is interpolated in 64-bit integers; the
// logarithms and powers split off the binary exponent the same way. Every step is exact or one correctly rounded
// IEEE operation, as upstream's, so the results are its bits on every system.
// (No 'long' below: the LP64 builds turn the game's 'long' into 'int', zcport/lp64.h.)

#include <stdint.h>
#include <math.h>
#include "port/game/q30_math.h"
#include "port/zscript30/base/zc_math_tables.h"

namespace
{

const double Q30_PI = 3.14159265358979323846;

#define Q30_TURN_BITS 24
#define Q30_TURN (1 << Q30_TURN_BITS)
#define Q30_QUARTER_TURN (Q30_TURN / 4)

int64_t radians_to_turns(double x)
{
    x = fmod(x, 2 * Q30_PI);
    return (int64_t)llround(x * (Q30_TURN / (2 * Q30_PI)));
}

double sin_turns(int64_t turns)
{
    uint32_t u = (uint32_t)turns & (Q30_TURN - 1);
    uint32_t quad = u >> (Q30_TURN_BITS - 2);
    uint32_t r = u & (Q30_QUARTER_TURN - 1);
    if(quad & 1)
        r = Q30_QUARTER_TURN - r;
    uint32_t index = r >> 12;
    uint32_t frac = r & 0xFFF;
    int64_t v = (int64_t)SIN_TABLE_Q30[index] * (0x1000 - frac) + (int64_t)SIN_TABLE_Q30[index + 1] * frac;
    double s = v * (1.0 / (double)((int64_t)1 << 42));
    return (quad & 2) ? -s : s;
}

double asin_lookup(double x)            // [0, 0.5]
{
    int64_t q = llround(x * (double)(1 << 24));
    uint32_t index = (uint32_t)(q >> 13);
    uint32_t frac = (uint32_t)(q & 0x1FFF);
    int64_t v = (int64_t)ASIN_TABLE_Q30[index] * (0x2000 - frac) + (int64_t)ASIN_TABLE_Q30[index + 1] * frac;
    return v * (1.0 / (double)((int64_t)1 << 43));
}

double atan_lookup(double t)            // [0, 1]
{
    int64_t q = llround(t * (double)(1 << 24));
    uint32_t index = (uint32_t)(q >> 14);
    uint32_t frac = (uint32_t)(q & 0x3FFF);
    int64_t v = (int64_t)ATAN_TABLE_Q30[index] * (0x4000 - frac) + (int64_t)ATAN_TABLE_Q30[index + 1] * frac;
    return v * (1.0 / (double)((int64_t)1 << 44));
}

int64_t log_mantissa_q44(const int32_t *table, double m1)  // log(1 + m1), m1 in [0, 1)
{
    int64_t q = llround(m1 * (double)(1 << 24));
    uint32_t index = (uint32_t)(q >> 14);
    uint32_t frac = (uint32_t)(q & 0x3FFF);
    return (int64_t)table[index] * (0x4000 - frac) + (int64_t)table[index + 1] * frac;
}

double exp2_frac(double f)              // 2^f, f in [0, 1)
{
    int64_t q = llround(f * (double)(1 << 24));
    uint32_t index = (uint32_t)(q >> 14);
    uint32_t frac = (uint32_t)(q & 0x3FFF);
    int64_t v = (int64_t)EXP2M1_TABLE_Q30[index] * (0x4000 - frac) + (int64_t)EXP2M1_TABLE_Q30[index + 1] * frac;
    return (double)(v + ((int64_t)1 << 44)) * (1.0 / (double)((int64_t)1 << 44));
}

double pow_integer(double base, double exponent)
{
    uint64_t n = (uint64_t)fabs(exponent);
    double r = 1.0;
    while(n)
    {
        if(n & 1)
            r *= base;
        base *= base;
        n >>= 1;
    }
    return exponent < 0 ? 1.0 / r : r;
}

}   // namespace

double q30_sin(double x)
{
    return sin_turns(radians_to_turns(x));
}

double q30_cos(double x)
{
    return sin_turns(radians_to_turns(x) + Q30_QUARTER_TURN);
}

double q30_tan(double x)
{
    int64_t turns = radians_to_turns(x);
    double s = sin_turns(turns);
    double c = sin_turns(turns + Q30_QUARTER_TURN);
    if(c == 0)
        return s > 0 ? 1e16 : -1e16;
    return s / c;
}

double q30_asin(double x)
{
    double ax = fabs(x);
    double r;
    if(ax <= 0.5)
        r = asin_lookup(ax);
    else if(ax <= 1.0)
        r = Q30_PI / 2 - 2.0 * asin_lookup(sqrt((1.0 - ax) * 0.5));
    else
        return asin(x);
    return x < 0 ? -r : r;
}

double q30_acos(double x)
{
    if(x > 0.5 && x <= 1.0)
        return 2.0 * asin_lookup(sqrt((1.0 - x) * 0.5));
    if(x < -0.5 && x >= -1.0)
        return Q30_PI - 2.0 * asin_lookup(sqrt((1.0 + x) * 0.5));
    if(x >= -0.5 && x <= 0.5)
        return Q30_PI / 2 - asin_lookup(fabs(x)) * (x < 0 ? -1.0 : 1.0);
    return acos(x);
}

double q30_atan2(double y, double x)
{
    if(y == 0)
        return x < 0 ? Q30_PI : 0.0;
    if(x == 0)
        return y < 0 ? -(Q30_PI / 2) : Q30_PI / 2;
    double ay = fabs(y), ax = fabs(x);
    double r;
    if(ay <= ax)
        r = atan_lookup(ay / ax);
    else
        r = Q30_PI / 2 - atan_lookup(ax / ay);
    if(x < 0)
        r = Q30_PI - r;
    return y < 0 ? -r : r;
}

double q30_log(double x)
{
    if(!(x > 0) || !isfinite(x))
        return log(x);
    int e;
    double m1 = frexp(x, &e) * 2.0 - 1.0;
    int64_t v = (int64_t)(e - 1) * LN2_Q44 + log_mantissa_q44(LN_TABLE_Q30, m1);
    return (double)v * (1.0 / (double)((int64_t)1 << 44));
}

double q30_log10(double x)
{
    if(!(x > 0) || !isfinite(x))
        return log10(x);
    static const double pow10[] =
    {
        1e-22, 1e-21, 1e-20, 1e-19, 1e-18, 1e-17, 1e-16, 1e-15, 1e-14, 1e-13, 1e-12,
        1e-11, 1e-10, 1e-9, 1e-8, 1e-7, 1e-6, 1e-5, 1e-4, 1e-3, 1e-2, 1e-1, 1e0, 1e1,
        1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11, 1e12, 1e13, 1e14, 1e15, 1e16,
        1e17, 1e18, 1e19, 1e20, 1e21, 1e22,
    };
    if(x >= 1e-22 && x <= 1e22)
        for(int i = 0; i < 45; i++)
            if(x == pow10[i])
                return (double)(i - 22);
    int e;
    double m1 = frexp(x, &e) * 2.0 - 1.0;
    int64_t v = (int64_t)(e - 1) * LOG10_2_Q44 + log_mantissa_q44(LOG10_TABLE_Q30, m1);
    return (double)v * (1.0 / (double)((int64_t)1 << 44));
}

double q30_pow(double base, double exponent)
{
    if(base == 0 || exponent == 0 || !isfinite(base) || !isfinite(exponent))
        return pow(base, exponent);
    if(exponent == floor(exponent) && fabs(exponent) < 9007199254740992.0)
        return pow_integer(base, exponent);
    if(base < 0)
        return pow(base, exponent);
    int e;
    double m1 = frexp(base, &e) * 2.0 - 1.0;
    int64_t lg = ((int64_t)(e - 1) << 44) + log_mantissa_q44(LOG2_TABLE_Q30, m1);
    double y = exponent * ((double)lg * (1.0 / (double)((int64_t)1 << 44)));
    if(y >= 1100.0)
        return HUGE_VAL;
    if(y <= -1100.0)
        return 0.0;
    double k = floor(y);
    double f = y - k;
    return ldexp(exp2_frac(f), (int)k);
}
