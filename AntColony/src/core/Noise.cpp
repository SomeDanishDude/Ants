#include "core/Noise.h"

#include "core/JsMath.h"
#include "core/Rng.h"

#include <cmath>

namespace ant {

Noise::Noise(Rng& rng) {
    std::array<uint8_t, 256> p{};
    for (int i = 0; i < 256; i++) p[i] = static_cast<uint8_t>(i);
    for (int i = 255; i > 0; i--) {
        const int j = rng.integer(i + 1);
        const uint8_t t = p[i]; p[i] = p[j]; p[j] = t;
    }
    for (int i = 0; i < 512; i++) perm_[i] = p[i & 255];
}

static inline double fade(double t) { return t * t * t * (t * (t * 6 - 15) + 10); }

static inline double grad(int h, double x, double y) {
    switch (h & 7) {
        case 0: return x + y;
        case 1: return -x + y;
        case 2: return x - y;
        case 3: return -x - y;
        case 4: return x;
        case 5: return -x;
        case 6: return y;
        default: return -y;
    }
}

double Noise::n2(double x, double y) const {
    const double fx = std::floor(x), fy = std::floor(y);
    const int X = js::toInt32(fx) & 255, Y = js::toInt32(fy) & 255;
    x -= fx; y -= fy;
    const double u = fade(x), v = fade(y);
    const auto& p = perm_;
    const int a = p[X] + Y, b = p[X + 1] + Y;
    return js::lerp(
        js::lerp(grad(p[a], x, y), grad(p[b], x - 1, y), u),
        js::lerp(grad(p[a + 1], x, y - 1), grad(p[b + 1], x - 1, y - 1), u),
        v) * 0.7071;
}

double Noise::fbm2(double x, double y, int oct, double lac, double gain) const {
    double sum = 0, amp = 1, norm = 0;
    for (int i = 0; i < oct; i++) {
        sum += n2(x, y) * amp;
        norm += amp; amp *= gain; x *= lac; y *= lac;
    }
    return sum / norm;
}

} // namespace ant
