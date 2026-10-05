#pragma once
// Navigation (port of nav.js): breadth-first "flow fields" over walkable cells (air touching a
// surface). Ants simply walk downhill on the field for their current goal.
// Change from the web version: fields are recomputed per tick (one field every 4 ticks) instead of
// per rendered frame, so behaviour no longer depends on the frame rate.
#include <array>
#include <cstdint>
#include <initializer_list>
#include <vector>

#include "sim/Materials.h"
#include "sim/Nest.h"
#include "sim/World.h"

namespace ant {

class Rng;
class Sim;

// Air touching a surface (small creatures can also stand on a water surface). The guard band
// makes the neighbour reads safe at the world edges; its OOB sentinel is not solid.
inline bool navWalkable(const World& w, ptrdiff_t i) {
    const auto& mat = w.mat;
    if (mat[i] != M::AIR) return false;
    const ptrdiff_t W = w.W;
    const auto& S = MP.solid;
    return S[mat[i - 1]] == 1 || S[mat[i + 1]] == 1 || S[mat[i - W]] == 1 || S[mat[i + W]] == 1 || mat[i + W] == M::WATER ||
           S[mat[i - W - 1]] == 1 || S[mat[i - W + 1]] == 1 || S[mat[i + W - 1]] == 1 || S[mat[i + W + 1]] == 1 ||
           // an ant is long enough to bridge a narrow gap (e.g. straight across a nest entrance hole)
           (S[mat[i + W - 2]] == 1 && S[mat[i + W + 2]] == 1);
}

inline bool wetNear(const World& w, ptrdiff_t i) {
    const auto& mat = w.mat;
    const ptrdiff_t W = w.W;
    return mat[i] == M::WATER || mat[i + W] == M::WATER || mat[i - 1] == M::WATER || mat[i + 1] == M::WATER || mat[i - W] == M::WATER;
}

// Flow-field goals
namespace F {
enum : int { OUT = 0, FOOD, BROOD, QUEEN, MIDDEN, DIG, NEST, TRASH, THREAT, PICKUP, DUMP, GRAIN, EDGE_L, EDGE_R, COUNT };
}
constexpr int NF = F::COUNT;
extern const char* const F_NAMES[NF];

constexpr int NAV_DX[8] = {-1, 0, 1, -1, 1, -1, 0, 1};
constexpr int NAV_DY[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
constexpr uint16_t NAV_UNREACH = 65534, NAV_UNKNOWN = 65535;

namespace io { struct SaveCodec; }

class Nav {
    friend struct io::SaveCodec;
public:
    explicit Nav(Sim& sim);

    void tick();                 // one field every 4 ticks, round robin
    void computeAll();
    void compute(int f);
    uint16_t dist(int f, int i) const { return fields[size_t(f)][size_t(i)]; }
    int step(int f, int x, int y, Rng& rng) const;   // best next cell towards the field's sources, or -1

    Sim& sim;
    std::array<std::vector<uint16_t>, NF> fields;
    std::array<int, NF> srcCount{};

private:
    std::vector<int> sources(int f) const;
    bool chamberSources(std::initializer_list<ChamberType> types, std::vector<int>& out, bool dryOnly = false) const;
    std::vector<int> q_;
    std::array<std::vector<int>, NF> touched_;   // per field: the cells its last search set
    int k_ = 0;
    int64_t tickCount_ = 0;
};

} // namespace ant
