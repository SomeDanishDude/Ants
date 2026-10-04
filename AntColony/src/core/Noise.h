#pragma once
// Seeded Perlin noise: exact port of the web version (AS.Noise).
#include <array>
#include <cstdint>

namespace ant {

class Rng;

class Noise {
public:
    explicit Noise(Rng& rng);
    double n2(double x, double y) const;
    double fbm2(double x, double y, int oct = 4, double lac = 2, double gain = 0.5) const;
    double fbm1(double x, int oct = 4, double off = 0) const { return fbm2(x, 0.37 + off, oct); }

private:
    std::array<uint8_t, 512> perm_{};
};

} // namespace ant
