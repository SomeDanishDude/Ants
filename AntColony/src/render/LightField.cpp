#include "render/LightField.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include <emmintrin.h>

#include "core/JsMath.h"
#include "core/Parallel.h"
#include "sim/Materials.h"
#include "sim/Nest.h"
#include "sim/World.h"

namespace ant {

namespace {
// distances are in fifths of a cell: 5 straight, 7 diagonal (chamfer)
constexpr int STEP = 5, DIAG = 7;
constexpr double LEAK_LEN = 16, GLOW_LEN = 9;    // cells for the light to fall to 37%
constexpr int LEAK_MAX = 64, GLOW_MAX = 40;      // cells: beyond this the light is gone
constexpr int SHIFT_LEAK = 0, SHIFT_GLOW = 8, SHIFT_OCCL = 16;
constexpr uint32_t LIGHT_BITS = 0xffffu, OCCL_BITS = 0xff0000u;
constexpr uint16_t FAR = 0xffff;
constexpr int BAND = 16;   // rows per parallel job
constexpr int PARTS = 4;   // classify sweeps the world in this many updates

// 0 solid; 1 open dug space: air, water and food lying in tunnels (not tunnels that loose soil has
// filled again: they keep their background); 2 open air: the sky, puddles, food on the ground
inline uint8_t classOf(uint8_t m, uint8_t bg) {
    if (m != M::AIR && m != M::WATER && m != M::FOOD) return 0;
    return bg ? 1 : 2;
}

inline uint32_t occlusion(int closed) { return uint32_t(js::round(255.0 * closed / 24)) << SHIFT_OCCL; }

uint64_t mix64(uint64_t h, uint64_t v) {
    h ^= v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2);
    return h;
}

uint64_t chamberKeyOf(const Nest* nest) {
    uint64_t key = 0;
    if (nest)
        for (const auto& c : nest->chambers)
            if (c->type == ChamberType::Queen || c->type == ChamberType::Brood)
                key = mix64(mix64(mix64(key, uint64_t(c->id)), uint64_t(c->type)), c->cells.size());
    return key;
}
} // namespace

void LightField::dirty(int i) {
    const int x = i % W_, y = i / W_;
    dx0_ = std::min(dx0_, x); dx1_ = std::max(dx1_, x);
    dy0_ = std::min(dy0_, y); dy1_ = std::max(dy1_, y);
}

void LightField::rebuildAll(const World& world) {
    const int W = world.W, H = world.H;
    const size_t N = size_t(W) * size_t(H);
    W_ = W; H_ = H;
    state_.resize(N);
    closed_.resize(N);
    meta_.assign(N, 0);
    wasLit_.assign(N, 0);
    dist_.assign(N, FAR);
    level_.assign(N, 0);
    lit_.clear();
    prevLit_.clear();
    const uint8_t* const mat = world.mat.data();
    const uint8_t* const bg = world.bg.data();
    const int bands = (H + BAND - 1) / BAND;
    parallel::forEach(bands, [&](int b) {
        for (size_t i = size_t(b * BAND) * W; i < size_t(std::min(H, (b + 1) * BAND)) * W; i++) state_[i] = classOf(mat[i], bg[i]);
    });
    // occlusion: the solid cells in the 5x5 around each cell (outside the world counts as solid)
    parallel::forEach(bands, [&](int b) {
        for (int y = b * BAND; y < std::min(H, (b + 1) * BAND); y++)
            for (int x = 0; x < W; x++) {
                int n = 0;
                for (int dy = -2; dy <= 2; dy++)
                    for (int dx = -2; dx <= 2; dx++) {
                        if (!dx && !dy) continue;
                        const int nx = x + dx, ny = y + dy;
                        if (nx < 0 || ny < 0 || nx >= W || ny >= H || state_[size_t(ny) * W + nx] == 0) n++;
                    }
                const size_t i = size_t(y) * W + x;
                closed_[i] = uint8_t(n);
                meta_[i] = state_[i] == 1 ? occlusion(n) : 0;
            }
    });
    fresh_ = false;
}

bool LightField::classify(const World& world, int part, int parts) {
    const size_t N = size_t(W_) * size_t(H_);
    const uint8_t* const mat = world.mat.data();
    const uint8_t* const bg = world.bg.data();
    uint8_t* const st = state_.data();
    changes_.clear();
    auto one = [&](size_t i) {
        const uint8_t s = classOf(mat[i], bg[i]);
        if (s != st[i]) {
            changes_.push_back({int(i), st[i]});
            st[i] = s;
        }
    };
    // 16 cells at a time (SSE2): fluid ? (bg ? 1 : 2) : 0, compared with the stored classes;
    // only blocks with a change are looked at cell by cell
    const __m128i air = _mm_set1_epi8(char(M::AIR)), water = _mm_set1_epi8(char(M::WATER)), food = _mm_set1_epi8(char(M::FOOD));
    const __m128i zero = _mm_setzero_si128(), ones = _mm_set1_epi8(1);
    // this part of the world (a sweep over all parts takes `parts` updates), in blocks of 16
    const size_t blocks = (N + 15) / 16;
    size_t i = blocks * size_t(part) / size_t(parts) * 16;
    const size_t end = std::min(N, blocks * size_t(part + 1) / size_t(parts) * 16);
    for (; i + 16 <= end; i += 16) {
        const __m128i m = _mm_loadu_si128(reinterpret_cast<const __m128i*>(mat + i));
        const __m128i g = _mm_loadu_si128(reinterpret_cast<const __m128i*>(bg + i));
        const __m128i fluid = _mm_and_si128(_mm_or_si128(_mm_or_si128(_mm_cmpeq_epi8(m, air), _mm_cmpeq_epi8(m, water)), _mm_cmpeq_epi8(m, food)), ones);
        const __m128i s = _mm_add_epi8(fluid, _mm_and_si128(fluid, _mm_cmpeq_epi8(g, zero)));
        const __m128i old = _mm_loadu_si128(reinterpret_cast<const __m128i*>(st + i));
        if (_mm_movemask_epi8(_mm_cmpeq_epi8(s, old)) == 0xffff) continue;
        for (size_t k = i; k < i + 16; k++) one(k);
    }
    for (; i < end; i++) one(i);
    return !changes_.empty();
}

void LightField::updateOcclusion() {
    const int W = W_, H = H_;
    for (const Change& c : changes_) {
        const uint8_t now = state_[size_t(c.i)];
        const int delta = (c.was == 0) == (now == 0) ? 0 : (now == 0 ? 1 : -1);
        const int x = c.i % W, y = c.i / W;
        for (int dy = -2; dy <= 2; dy++)
            for (int dx = -2; dx <= 2; dx++) {
                const int nx = x + dx, ny = y + dy;
                if (nx < 0 || ny < 0 || nx >= W || ny >= H) continue;
                const size_t j = size_t(ny) * W + nx;
                if (delta && (dx || dy)) closed_[j] = uint8_t(closed_[j] + delta);
                const uint32_t occl = state_[j] == 1 ? occlusion(closed_[j]) : 0;
                if ((meta_[j] & OCCL_BITS) != occl) {
                    meta_[j] = (meta_[j] & ~OCCL_BITS) | occl;
                    dirty(int(j));
                }
            }
    }
}

void LightField::spread(std::vector<Source>& seeds, double len, int maxCells, int shift) {
    const int W = W_, H = H_;
    const uint8_t* const st = state_.data();
    const int maxD = maxCells * STEP;
    if (int(buckets_.size()) <= maxD) buckets_.resize(size_t(maxD) + 1);
    // the light keeps 70% one cell into a wall and another 55% in the next
    const int wall1 = int(js::round(-std::log(0.70) * len * STEP)), wall2 = int(js::round(-std::log(0.55) * len * STEP));
    auto offer = [&](int j, int d, uint8_t lvl) {
        if (d > maxD || d >= dist_[size_t(j)]) return;
        if (dist_[size_t(j)] == FAR) distTouched_.push_back(j);
        dist_[size_t(j)] = uint16_t(d);
        level_[size_t(j)] = lvl;
        buckets_[size_t(d)].push_back(j);
    };
    for (const Source& s : seeds) offer(s.i, s.d, 0);
    for (int d = 0; d <= maxD; d++) {
        std::vector<int>& b = buckets_[size_t(d)];
        for (size_t k = 0; k < b.size(); k++) {   // every step costs > 0, so b doesn't grow here
            const int i = b[k];
            if (dist_[size_t(i)] != d) continue;      // improved since it was queued
            const uint8_t lvl = level_[size_t(i)];
            if (lvl >= 2) continue;
            const int x = i % W, y = i / W;
            for (int dy = -1; dy <= 1; dy++) {
                const int ny = y + dy;
                if (ny < 0 || ny >= H) continue;
                for (int dx = -1; dx <= 1; dx++) {
                    const int nx = x + dx;
                    if ((dx == 0 && dy == 0) || nx < 0 || nx >= W) continue;
                    const int j = ny * W + nx;
                    const bool diag = dx != 0 && dy != 0;
                    if (st[j] == 1) {
                        if (lvl == 0) offer(j, d + (diag ? DIAG : STEP), 0);
                    } else if (st[j] == 0) {
                        offer(j, d + (lvl == 0 ? wall1 : wall2) + (diag ? DIAG - STEP : 0), uint8_t(lvl + 1));
                    }
                }
            }
        }
        b.clear();
    }
    std::vector<uint8_t> val(size_t(maxD) + 1);
    for (int d = 0; d <= maxD; d++) val[size_t(d)] = uint8_t(js::round(255 * std::exp(-d / (len * STEP))));
    for (int i : distTouched_) {
        const uint32_t v = val[dist_[size_t(i)]];
        if (v) {
            if (!(meta_[size_t(i)] & LIGHT_BITS)) lit_.push_back(i);
            meta_[size_t(i)] |= v << shift;
        }
        dist_[size_t(i)] = FAR;
    }
    distTouched_.clear();
}

void LightField::rebuildLight(const Nest* nest) {
    const int W = W_, H = H_;
    // forget the old light, remembering it so only what changed is reported
    std::swap(prevLit_, lit_);
    lit_.clear();
    oldLight_.resize(prevLit_.size());
    for (size_t k = 0; k < prevLit_.size(); k++) {
        const size_t i = size_t(prevLit_[k]);
        oldLight_[k] = uint16_t(meta_[i] & LIGHT_BITS);
        meta_[i] &= ~LIGHT_BITS;
        wasLit_[i] = 1;
    }

    // daylight: from the open air into the openings of the dug space (straight down or from the side)
    sky_.assign(size_t(W), -1);
    int left = W;
    for (int y = 0; y < H && left; y++) {
        const uint8_t* const row = state_.data() + size_t(y) * W;
        for (int x = 0; x < W; x++)
            if (sky_[size_t(x)] < 0 && row[x] != 2) { sky_[size_t(x)] = y; left--; }
    }
    for (int& s : sky_) if (s < 0) s = H;
    seeds_.clear();
    for (int x = 0; x < W; x++) {
        const int top = sky_[size_t(x)];
        const int side = std::min(H, std::max(x > 0 ? sky_[size_t(x - 1)] : 0, x + 1 < W ? sky_[size_t(x + 1)] : 0));
        for (int y = top; y < std::max(side, top + 1) && y < H; y++)
            if (state_[size_t(y) * W + x] == 1) seeds_.push_back({y * W + x, 0});
    }
    spread(seeds_, LEAK_LEN, LEAK_MAX, SHIFT_LEAK);

    // the warm glow of the queen's chamber and the nurseries, brightest at the middle
    seeds_.clear();
    if (nest) {
        const int N = W * H;
        for (const auto& c : nest->chambers) {
            if (c->type != ChamberType::Queen && c->type != ChamberType::Brood) continue;
            const int start = c->type == ChamberType::Queen ? 0 : int(js::round(-std::log(0.75) * GLOW_LEN * STEP));
            for (int i : c->cells) {
                if (i < 0 || i >= N || state_[size_t(i)] != 1) continue;
                const double dx = i % W - c->cx, dy = i / W - c->cy;
                seeds_.push_back({i, start + int(js::round(std::sqrt(dx * dx + dy * dy) * STEP))});
            }
        }
    }
    spread(seeds_, GLOW_LEN, GLOW_MAX, SHIFT_GLOW);
    chamberKey_ = chamberKeyOf(nest);

    // what changed: light where there was none, and old light that differs
    for (int i : lit_)
        if (!wasLit_[size_t(i)]) dirty(i);
    for (size_t k = 0; k < prevLit_.size(); k++) {
        const size_t i = size_t(prevLit_[k]);
        if ((meta_[i] & LIGHT_BITS) != oldLight_[k]) dirty(int(i));
        wasLit_[i] = 0;
    }
}

LightField::Rect LightField::takeDirty() {
    const Rect r{dx0_, dy0_, dx1_, dy1_};
    dx0_ = W_; dy0_ = H_; dx1_ = -1; dy1_ = -1;
    return r;
}

bool LightField::update(const World& world, const Nest* nest) {
    changes_.clear();
    if (fresh_ || world.W != W_ || world.H != H_) {
        rebuildAll(world);
        rebuildLight(nest);
        dx0_ = 0; dy0_ = 0; dx1_ = W_ - 1; dy1_ = H_ - 1;
        version_ = world.version;
        pending_ = 0;
        return true;
    }
    // after the world changed, sweep all of it once (a part per update), wherever the change was
    if (world.version != version_) {
        version_ = world.version;
        pending_ = PARTS;
    }
    bool changed = false;
    if (pending_ > 0) {
        changed = classify(world, part_, PARTS);
        part_ = (part_ + 1) % PARTS;
        pending_--;
    }
    const uint64_t key = chamberKeyOf(nest);
    if (!changed && key == chamberKey_) return false;
    if (changed) updateOcclusion();
    rebuildLight(nest);
    return dx1_ >= dx0_;
}

} // namespace ant
