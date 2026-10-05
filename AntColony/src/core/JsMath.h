#pragma once
// Helpers that reproduce JavaScript number semantics exactly, so the C++ port computes the
// same results as the web prototype (world generation must match bit for bit).
#include <cmath>
#include <cstdint>
#include <initializer_list>

namespace js {

// Math.round: rounds .5 toward +infinity (C++ std::round rounds away from zero).
inline double round(double x) {
    const double r = std::floor(x);
    return (x - r >= 0.5) ? r + 1.0 : r;
}

// ToInt32: what `x | 0` does in JS (truncate, wrap modulo 2^32; NaN/inf -> 0).
int32_t toInt32Slow(double x);   // out of range, NaN or infinite (JsMath.cpp)
inline int32_t toInt32(double x) {
    // in range, a C++ cast truncates toward zero exactly like JS (NaN fails both tests)
    if (x > -2147483649.0 && x < 2147483648.0) [[likely]] return static_cast<int32_t>(x);
    return toInt32Slow(x);
}
inline int32_t toInt32SlowImpl(double x) {
    if (!std::isfinite(x)) return 0;
    double t = std::trunc(x);
    if (t >= -2147483648.0 && t <= 2147483647.0) return static_cast<int32_t>(t);
    double m = std::fmod(t, 4294967296.0);
    if (m < 0) m += 4294967296.0;
    return static_cast<int32_t>(static_cast<uint32_t>(m));
}
inline uint32_t toUint32(double x) { return static_cast<uint32_t>(toInt32(x)); }

// Typed-array stores (Uint8Array / Uint16Array / Int16Array) of a JS number.
inline uint8_t toU8(double x) { return static_cast<uint8_t>(toInt32(x) & 0xFF); }
inline uint16_t toU16(double x) { return static_cast<uint16_t>(toInt32(x) & 0xFFFF); }
inline int16_t toI16(double x) { return static_cast<int16_t>(static_cast<uint16_t>(toInt32(x) & 0xFFFF)); }

// Math.imul
inline uint32_t imul(uint32_t a, uint32_t b) { return a * b; }

// Math.hypot(a, b) exactly as V8 computes it (normalise by the larger value, Kahan-summed squares).
inline double hypot(double a, double b) {
    if (std::isnan(a) || std::isnan(b)) return (std::isinf(a) || std::isinf(b)) ? INFINITY : NAN;
    const double fa = std::fabs(a), fb = std::fabs(b);
    const double mx = fa > fb ? fa : fb;
    if (std::isinf(mx)) return INFINITY;
    if (mx == 0) return 0;
    double sum = 0, comp = 0;
    for (double v : {fa, fb}) {
        const double n = v / mx;
        const double summand = n * n - comp;
        const double prelim = sum + summand;
        comp = (prelim - sum) - summand;
        sum = prelim;
    }
    return std::sqrt(sum) * mx;
}

inline double clamp(double v, double a, double b) { return v < a ? a : (v > b ? b : v); }
inline double lerp(double a, double b, double t) { return a + (b - a) * t; }
inline double smooth(double t) { return t * t * (3 - 2 * t); }

// Math.floor returning an int (for indices); values here are always small.
inline int ifloor(double x) { return static_cast<int>(std::floor(x)); }
inline int iround(double x) { return static_cast<int>(js::round(x)); }

} // namespace js
