#ifndef BLOUB_MATH_H
#define BLOUB_MATH_H

#include <stdint.h>

namespace bloub {

constexpr double kPi = 3.14159265358979323846;
constexpr double kTau = 6.28318530717958647692;

// Thin wrappers over libm on the target and over JS Math imports in the
// freestanding WebAssembly host build. See bloub_math.cpp.
double bsin(double x);
double bcos(double x);
double batan2(double y, double x);
double bacos(double x);
double basin(double x);
double bpow(double x, double y);
double bfloor(double x);
double bfabs(double x);
double bsqrt(double x);

inline double clamp(double v, double lo = 0.0, double hi = 1.0) {
    return v < lo ? lo : (v > hi ? hi : v);
}

inline double lerp(double a, double b, double t) {
    return a + (b - a) * t;
}

// Use bpow() for the integer powers, matching JavaScript's `**` operator (V8
// evaluates it with Math.pow, whose last bit can differ from chained products).
inline double easeOutCubic(double t) {
    return 1.0 - bpow(1.0 - t, 3.0);
}

inline double easeInOutCubic(double t) {
    if (t < 0.5) {
        return 4.0 * bpow(t, 3.0);
    }
    return 1.0 - bpow(-2.0 * t + 2.0, 3.0) / 2.0;
}

inline double easeOutQuint(double t) {
    return 1.0 - bpow(1.0 - t, 5.0);
}

inline double jsRound(double v) {
    return bfloor(v + 0.5);
}

// Short path rounding used by Bloub's r2(): Math.round(v * 100) / 100.
inline double r2(double v) {
    return jsRound(v * 100.0) / 100.0;
}

// Positive modulo: x - period * floor(x / period).
inline double wrap(double t, double period) {
    return t - period * bfloor(t / period);
}

inline double frac(double t) {
    return t - bfloor(t);
}

inline bool isFiniteNumber(double v) {
    return v == v && v <= 1.7976931348623157e308 && v >= -1.7976931348623157e308;
}

// Seamless periodic 1D noise matching Bloub's loopNoise().
double loopNoise(double t, double period, double seed = 0.0);

// Deterministic mulberry32 generator matching Bloub's createRng() bit for bit.
struct Rng {
    uint32_t a;

    explicit Rng(uint32_t seed) : a(seed) {}

    double next() {
        a += 0x6d2b79f5u;
        uint32_t t = a;
        t = (t ^ (t >> 15)) * (1u | t);
        t = (t + (t ^ (t >> 7)) * (61u | t)) ^ t;
        return static_cast<double>(t ^ (t >> 14)) / 4294967296.0;
    }
};

}  // namespace bloub

#endif  // BLOUB_MATH_H
