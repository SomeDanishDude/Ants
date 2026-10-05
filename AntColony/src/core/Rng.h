#pragma once
// Random numbers.
//  - Rng: exact port of the web version's sfc32 generator seeded by the cyrb128 string hash,
//    used for world generation (seeded) and for the simulation's own randomness.
//  - FastRng: xoshiro128** for hot physics loops (replaces JS Math.random).
#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace ant {

std::array<uint32_t, 4> cyrb128(const std::string& str);

class Rng {
public:
    Rng() : Rng(std::array<uint32_t, 4>{1, 2, 3, 4}) {}
    explicit Rng(const std::string& seed);
    explicit Rng(const std::array<uint32_t, 4>& state, bool warmup = true);

    uint32_t u32();
    double next() { return u32() / 4294967296.0; }
    int    integer(int n) { return static_cast<int>(next() * n); }          // rng.int(n), n >= 0
    double range(double a, double b) { return a + (b - a) * next(); }
    int    irange(int a, int b);                                                // a + floor((b-a+1)*next())
    bool   chance(double p) { return next() < p; }
    int    sign() { return next() < 0.5 ? -1 : 1; }
    double gauss();
    double expo(double mean);                                                   // rng.exp(mean)

    template <class T> const T& pick(const std::vector<T>& v) { return v[static_cast<size_t>(next() * v.size())]; }
    template <class T, size_t N> const T& pick(const std::array<T, N>& v) { return v[static_cast<size_t>(next() * N)]; }
    // Index into a list of weights (insertion order like a JS object's string keys).
    size_t weighted(const std::vector<double>& weights);
    template <class K> const K& weighted(const std::vector<std::pair<K, double>>& kv) {
        double total = 0;
        for (auto& p : kv) total += p.second;
        double r = next() * total;
        for (auto& p : kv) { r -= p.second; if (r <= 0) return p.first; }
        return kv.front().first;
    }

    Rng fork(const std::string& label);
    std::array<uint32_t, 4> state() const { return {a_, b_, c_, d_}; }
    void setState(const std::array<uint32_t, 4>& s) { a_ = s[0]; b_ = s[1]; c_ = s[2]; d_ = s[3]; }

private:
    uint32_t a_, b_, c_, d_;
};

class FastRng {
public:
    FastRng() : FastRng(std::array<uint32_t, 4>{0x9E3779B9u, 0x243F6A88u, 0xB7E15162u, 0x8AED2A6Bu}) {}
    explicit FastRng(const std::array<uint32_t, 4>& s) : s_(s) { if (!(s_[0] | s_[1] | s_[2] | s_[3])) s_[0] = 1; }
    uint32_t u32() {
        const uint32_t result = rotl(s_[1] * 5, 7) * 9;
        const uint32_t t = s_[1] << 9;
        s_[2] ^= s_[0]; s_[3] ^= s_[1]; s_[1] ^= s_[2]; s_[0] ^= s_[3];
        s_[2] ^= t; s_[3] = rotl(s_[3], 11);
        return result;
    }
    double next() { return (u32() >> 8) * (1.0 / 16777216.0); }   // [0,1)
    float  nextf() { return (u32() >> 8) * (1.0f / 16777216.0f); }
    const std::array<uint32_t, 4>& state() const { return s_; }
    void setState(const std::array<uint32_t, 4>& s) { s_ = s; }
private:
    static uint32_t rotl(uint32_t x, int k) { return (x << k) | (x >> (32 - k)); }
    std::array<uint32_t, 4> s_;
};

// Truly random values from the OS (BCryptGenRandom).
std::array<uint32_t, 4> cryptoState();
std::string randomSeed();   // e.g. "K3J9X-7FQ1M" (same alphabet/format as the web version)

} // namespace ant
