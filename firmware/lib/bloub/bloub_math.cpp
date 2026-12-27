#include "bloub_math.h"

#if defined(__wasm__)
// Host verification only: the test runner instantiates the module with these
// imports mapped to the JavaScript Math functions. The ESP32 build below uses
// the normal C math library.
extern "C" {
double env_sin(double x);
double env_cos(double x);
double env_atan2(double y, double x);
double env_acos(double x);
double env_asin(double x);
double env_pow(double x, double y);
double env_floor(double x);
double env_fabs(double x);
double env_sqrt(double x);
}

namespace bloub {
double bsin(double x) { return env_sin(x); }
double bcos(double x) { return env_cos(x); }
double batan2(double y, double x) { return env_atan2(y, x); }
double bacos(double x) { return env_acos(x); }
double basin(double x) { return env_asin(x); }
double bpow(double x, double y) { return env_pow(x, y); }
double bfloor(double x) { return env_floor(x); }
double bfabs(double x) { return env_fabs(x); }
double bsqrt(double x) { return env_sqrt(x); }
}  // namespace bloub

#else

#include <math.h>

namespace bloub {
double bsin(double x) { return sin(x); }
double bcos(double x) { return cos(x); }
double batan2(double y, double x) { return atan2(y, x); }
double bacos(double x) { return acos(clamp(x, -1.0, 1.0)); }
double basin(double x) { return asin(clamp(x, -1.0, 1.0)); }
double bpow(double x, double y) { return pow(x, y); }
double bfloor(double x) { return floor(x); }
double bfabs(double x) { return fabs(x); }
double bsqrt(double x) { return sqrt(x); }
}  // namespace bloub

#endif

namespace bloub {

double loopNoise(double t, double period, double seed) {
    const double p = (t / period) * kTau;
    return 0.55 * bsin(p + seed) +
           0.3 * bsin(2.0 * p + seed * 1.7 + 1.1) +
           0.15 * bsin(3.0 * p + seed * 2.3 + 2.4);
}

}  // namespace bloub
