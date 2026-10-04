#pragma once
// Integer hashes: hash2 (exact port of AS.hash2, per-cell texture variation) and an FNV-1a
// hasher used by the tests to compare state against reference data from the web version.
#include <cstdint>
#include <cstring>
#include <string_view>

namespace ant {

inline uint32_t hash2(int32_t x, int32_t y, int32_t s) {
    uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u +
                 static_cast<uint32_t>(s) * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return h;
}

class Fnv1a {
public:
    void bytes(const void* data, size_t n) {
        const auto* p = static_cast<const uint8_t*>(data);
        for (size_t i = 0; i < n; i++) { h_ ^= p[i]; h_ *= 16777619u; }
    }
    void u8(uint8_t v) { bytes(&v, 1); }
    void u32(uint32_t v) { bytes(&v, 4); }        // little-endian on x64
    void f64(double v) { bytes(&v, 8); }          // IEEE-754 bits, little-endian
    void str(std::string_view s) { bytes(s.data(), s.size()); u8(0); }
    uint32_t value() const { return h_; }
private:
    uint32_t h_ = 2166136261u;
};

} // namespace ant
