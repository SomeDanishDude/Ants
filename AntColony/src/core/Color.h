#pragma once
// Colours are packed exactly like the web version's ImageData words: 0xAABBGGRR on a
// little-endian machine, i.e. bytes R,G,B,A in memory, which is also what SFML textures expect.
#include <algorithm>
#include <array>
#include <cstdint>
#include <string_view>

#include "core/JsMath.h"

namespace ant {

using Rgb = std::array<double, 3>;

inline uint32_t rgba(double r, double g, double b, double a = 255) {
    return (static_cast<uint32_t>(js::toInt32(a) & 255) << 24) | (static_cast<uint32_t>(js::toInt32(b) & 255) << 16) |
           (static_cast<uint32_t>(js::toInt32(g) & 255) << 8) | static_cast<uint32_t>(js::toInt32(r) & 255);
}

inline int hexNibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return 0;
}
// "#rrggbb" -> {r,g,b}
inline Rgb hexRgb(std::string_view h) {
    return {double(hexNibble(h[1]) * 16 + hexNibble(h[2])), double(hexNibble(h[3]) * 16 + hexNibble(h[4])),
            double(hexNibble(h[5]) * 16 + hexNibble(h[6]))};
}
inline uint32_t hexU32(std::string_view h, double a = 255) { const Rgb c = hexRgb(h); return rgba(c[0], c[1], c[2], a); }

inline Rgb mixRgb(const Rgb& a, const Rgb& b, double t) {
    return {a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t};
}
inline Rgb shadeRgb(const Rgb& c, double f) {
    return {js::clamp(c[0] * f, 0, 255), js::clamp(c[1] * f, 0, 255), js::clamp(c[2] * f, 0, 255)};
}
inline Rgb u32Rgb(uint32_t u) { return {double(u & 255), double((u >> 8) & 255), double((u >> 16) & 255)}; }

// AS.blendU32: mix two packed colours (result alpha 255)
inline uint32_t blendU32(uint32_t c, uint32_t d, double t) {
    const double ia = 1 - t;
    const double r = (c & 255) * ia + (d & 255) * t;
    const double g = ((c >> 8) & 255) * ia + ((d >> 8) & 255) * t;
    const double b = ((c >> 16) & 255) * ia + ((d >> 16) & 255) * t;
    return (255u << 24) | (static_cast<uint32_t>(js::toInt32(b) & 255) << 16) |
           (static_cast<uint32_t>(js::toInt32(g) & 255) << 8) | static_cast<uint32_t>(js::toInt32(r) & 255);
}

} // namespace ant
