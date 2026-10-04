#include "core/Rng.h"

#include <cmath>

#include <windows.h>
#include <bcrypt.h>
#pragma comment(lib, "bcrypt.lib")

namespace ant {

std::array<uint32_t, 4> cyrb128(const std::string& str) {
    uint32_t h1 = 1779033703u, h2 = 3144134277u, h3 = 1013904242u, h4 = 2773480762u;
    for (unsigned char ch : str) {
        const uint32_t k = ch;   // seeds are ASCII, so bytes == UTF-16 code units
        h1 = h2 ^ ((h1 ^ k) * 597399067u);
        h2 = h3 ^ ((h2 ^ k) * 2869860233u);
        h3 = h4 ^ ((h3 ^ k) * 951274213u);
        h4 = h1 ^ ((h4 ^ k) * 2716044179u);
    }
    h1 = (h3 ^ (h1 >> 18)) * 597399067u;
    h2 = (h4 ^ (h2 >> 22)) * 2869860233u;
    h3 = (h1 ^ (h3 >> 17)) * 951274213u;
    h4 = (h2 ^ (h4 >> 19)) * 2716044179u;
    h1 ^= h2 ^ h3 ^ h4;
    h2 ^= h1; h3 ^= h1; h4 ^= h1;
    return {h1, h2, h3, h4};
}

Rng::Rng(const std::string& seed) : Rng(cyrb128(seed)) {}

Rng::Rng(const std::array<uint32_t, 4>& s, bool warmup) : a_(s[0]), b_(s[1]), c_(s[2]), d_(s[3]) {
    if (warmup) for (int i = 0; i < 15; i++) u32();
}

uint32_t Rng::u32() {
    uint32_t a = a_, b = b_, c = c_, d = d_;
    const uint32_t t = a + b + d;
    d = d + 1;
    a = b ^ (b >> 9);
    b = c + (c << 3);
    c = (c << 21) | (c >> 11);
    c = c + t;
    a_ = a; b_ = b; c_ = c; d_ = d;
    return t;
}

int Rng::irange(int a, int b) {
    return a + static_cast<int>(std::floor((static_cast<double>(b) - a + 1) * next()));
}

double Rng::gauss() {
    double u = 0, v = 0;
    while (u == 0) u = next();
    while (v == 0) v = next();
    return std::sqrt(-2 * std::log(u)) * std::cos(2 * 3.141592653589793 * v);
}

double Rng::expo(double mean) { return -std::log(1 - next()) * mean; }

size_t Rng::weighted(const std::vector<double>& weights) {
    double total = 0;
    for (double w : weights) total += w;
    double r = next() * total;
    for (size_t i = 0; i < weights.size(); i++) { r -= weights[i]; if (r <= 0) return i; }
    return 0;
}

Rng Rng::fork(const std::string& label) {
    return Rng(std::to_string(u32()) + ":" + label);
}

std::array<uint32_t, 4> cryptoState() {
    std::array<uint32_t, 4> s{};
    BCryptGenRandom(nullptr, reinterpret_cast<PUCHAR>(s.data()), sizeof(s), BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    if (!(s[0] | s[1] | s[2] | s[3])) s[0] = 0x2545F491u;
    return s;
}

std::string randomSeed() {
    std::array<uint32_t, 2> a{};
    BCryptGenRandom(nullptr, reinterpret_cast<PUCHAR>(a.data()), sizeof(a), BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    static const char* chars = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    std::string s;
    uint32_t n = a[0], m = a[1];
    for (int i = 0; i < 5; i++) { s += chars[n % 32]; n /= 32; }
    s += '-';
    for (int i = 0; i < 5; i++) { s += chars[m % 32]; m /= 32; }
    return s;
}

} // namespace ant
