// Upstream 3.0's deterministic math (its base/zc_math.cpp in MathsMode::New, the only trig its gameplay has used
// since replay version 59, replay or not): integer turns and Q30 tables instead of libm, so results are the same
// on every system. Where upstream calls zc::math::Sin, Cos, ArcTan2 and the like, 2.55/3.0 quests take the zc_
// forms below and get upstream's values to the last bit (libm's sin(5*PI/6) is 0.49999999999999994, upstream's
// 0.5: Canvas64's wavy rows). 2.53 quests keep libm, so they stay byte-identical.
// The tables are src/port/zscript30/base/zc_math_tables.h (the ZScript 3.0 compiler's copy of upstream's).

#ifndef Q30_MATH_H
#define Q30_MATH_H

#include <math.h>

#include "port/game/zc_rng.h"       // zc_rng_upstream: the loaded quest is 2.55 or 3.0

#ifdef ZC_PORT

double q30_sin(double x);
double q30_cos(double x);
double q30_tan(double x);
double q30_asin(double x);
double q30_acos(double x);
double q30_atan2(double y, double x);
double q30_log(double x);
double q30_log10(double x);
double q30_pow(double base, double exponent);

inline double zc_sin(double x) { return zc_rng_upstream ? q30_sin(x) : sin(x); }
inline double zc_cos(double x) { return zc_rng_upstream ? q30_cos(x) : cos(x); }
inline double zc_tan(double x) { return zc_rng_upstream ? q30_tan(x) : tan(x); }
inline double zc_asin(double x) { return zc_rng_upstream ? q30_asin(x) : asin(x); }
inline double zc_acos(double x) { return zc_rng_upstream ? q30_acos(x) : acos(x); }
inline double zc_atan2(double y, double x) { return zc_rng_upstream ? q30_atan2(y, x) : atan2(y, x); }
inline double zc_log(double x) { return zc_rng_upstream ? q30_log(x) : log(x); }
inline double zc_log10(double x) { return zc_rng_upstream ? q30_log10(x) : log10(x); }
inline double zc_pow(double b, double e) { return zc_rng_upstream ? q30_pow(b, e) : pow(b, e); }

// A script number (ten-thousandths) as a double, and one in degrees as radians: upstream's zslong_to_double and
// zslong_degrees_to_radians, the one multiply its optimized builds make of the division (Sqrt(8.9401) is 2.99, not
// 2.9899). 2.53 quests keep the division.
inline double zc_script_num(int v) { return zc_rng_upstream ? v * 0.0001 : v / 10000.0; }
inline double zc_script_radians(int v)
{
    return zc_rng_upstream ? v * (3.14159265358979323846 / 180.0 / 10000.0) : (v / 10000.0) * 3.14159265358979323846 / 180.0;
}
inline float zc_script_numf(int v) { return zc_rng_upstream ? (float)v * (1.0f / 10000.0f) : (float)v / 10000.0f; }   // (the same, for draws' numbers)

#else   // the Allegro reference build: libm

inline double zc_sin(double x) { return sin(x); }
inline double zc_cos(double x) { return cos(x); }
inline double zc_tan(double x) { return tan(x); }
inline double zc_asin(double x) { return asin(x); }
inline double zc_acos(double x) { return acos(x); }
inline double zc_atan2(double y, double x) { return atan2(y, x); }
inline double zc_log(double x) { return log(x); }
inline double zc_log10(double x) { return log10(x); }
inline double zc_pow(double b, double e) { return pow(b, e); }
inline double zc_script_num(int v) { return v / 10000.0; }
inline double zc_script_radians(int v) { return (v / 10000.0) * 3.14159265358979323846 / 180.0; }
inline float zc_script_numf(int v) { return (float)v / 10000.0f; }

#endif

#endif
