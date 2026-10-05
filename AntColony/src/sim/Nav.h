#pragma once
// Navigation (port of nav.js). M1: the walkability tests shared with the nest; the BFS flow-field
// Nav class follows in M3.
#include "sim/Materials.h"
#include "sim/World.h"

namespace ant {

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

} // namespace ant
