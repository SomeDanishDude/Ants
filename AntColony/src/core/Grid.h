#pragma once
// Per-cell storage with a guard band of sentinel cells before and after the real grid.
// Indices stay i = y*W + x (exactly like the JS typed arrays), and reads slightly outside the
// world (up to 8 rows) land in the guard band instead of out of bounds. The web version relied on
// out-of-range typed-array reads returning `undefined`; the material grid uses the M::OOB sentinel
// so all comparisons against real materials fail the same way.
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace ant {

template <class T>
class Grid {
public:
    void init(int W, int H, T sentinel = T{}) {
        W_ = W; N_ = ptrdiff_t(W) * H; G_ = 8 * ptrdiff_t(W) + 16; sentinel_ = sentinel;
        buf_.assign(size_t(N_ + 2 * G_), sentinel);
        std::fill(buf_.begin() + G_, buf_.begin() + G_ + N_, T{});
        p_ = buf_.data() + G_;
    }
    T& operator[](ptrdiff_t i) {
#ifndef NDEBUG
        assert(i >= -G_ && i < N_ + G_ && "grid index outside the guard band");
#endif
        return p_[i];
    }
    const T& operator[](ptrdiff_t i) const {
#ifndef NDEBUG
        assert(i >= -G_ && i < N_ + G_ && "grid index outside the guard band");
#endif
        return p_[i];
    }
    T* data() { return p_; }
    const T* data() const { return p_; }
    ptrdiff_t size() const { return N_; }
    size_t bytes() const { return size_t(N_) * sizeof(T); }
    void fill(T v) { std::fill(p_, p_ + N_, v); }
    void copyFrom(const T* src) { std::copy(src, src + N_, p_); }
    // True if nothing has written into the guard bands (out-of-bounds writes are bugs).
    bool guardsIntact() const {
        for (ptrdiff_t k = 0; k < G_; k++) if (!(buf_[size_t(k)] == sentinel_) || !(buf_[size_t(G_ + N_ + k)] == sentinel_)) return false;
        return true;
    }
    void resetGuards() {
        std::fill(buf_.begin(), buf_.begin() + G_, sentinel_);
        std::fill(buf_.begin() + G_ + N_, buf_.end(), sentinel_);
    }

private:
    std::vector<T> buf_;
    T* p_ = nullptr;
    ptrdiff_t W_ = 0, N_ = 0, G_ = 0;
    T sentinel_{};
};

} // namespace ant
