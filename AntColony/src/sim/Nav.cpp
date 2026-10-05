#include "sim/Nav.h"

#include <algorithm>
#include <cmath>

#include "core/Rng.h"
#include "core/JsMath.h"
#include "sim/Colony.h"
#include "sim/Creatures.h"
#include "sim/Sim.h"

namespace ant {

const char* const F_NAMES[NF] = {"out", "food", "brood", "queen", "midden", "dig", "nest", "trash", "threat", "pickup", "dump", "grain", "edgeL", "edgeR"};

namespace {
// round-robin recompute order (dig and grain twice: they change fastest)
const int ORDER[] = {F::OUT, F::DIG, F::FOOD, F::GRAIN, F::BROOD, F::PICKUP, F::QUEEN, F::TRASH, F::EDGE_L, F::NEST,
                     F::MIDDEN, F::THREAT, F::DIG, F::GRAIN, F::DUMP, F::EDGE_R, F::OUT};
}

Nav::Nav(Sim& s) : sim(s) {
    const size_t N = size_t(s.world->N);
    for (auto& f : fields) f.assign(N, NAV_UNKNOWN);
    q_.assign(N, 0);
}

void Nav::tick() {
    tickCount_++;
    if ((tickCount_ & 3) == 0) compute(ORDER[size_t(k_++) % std::size(ORDER)]);
}

void Nav::computeAll() {
    for (int f = 0; f < NF; f++) compute(f);
}

bool Nav::chamberSources(std::initializer_list<ChamberType> types, std::vector<int>& out, bool dryOnly) const {
    const World& w = *sim.world;
    bool any = false;
    for (const auto& c : sim.nest->chambers) {
        if (std::find(types.begin(), types.end(), c->type) == types.end()) continue;
        for (int i : c->cells)
            if (navWalkable(w, i) && !(dryOnly && wetNear(w, i))) { out.push_back(i); any = true; }
    }
    return any;
}

std::vector<int> Nav::sources(int f) const {
    const World& w = *sim.world;
    const int W = w.W;
    const Nest& nest = *sim.nest;
    const Colony* col = sim.colony.get();
    std::vector<int> out;
    using CT = ChamberType;
    switch (f) {
        case F::OUT:
            // just above the ground line (or on top of whatever has piled up there)
            for (int x = 1; x < W - 1; x++) out.push_back(w.groundAir(x) * W + x);
            break;
        case F::FOOD:
            if (!chamberSources({CT::Food}, out)) chamberSources({CT::Queen, CT::Rest, CT::Brood}, out);
            break;
        case F::BROOD:
            if (!chamberSources({CT::Brood}, out, true) && !chamberSources({CT::Queen, CT::Rest, CT::Food}, out, true))
                chamberSources({CT::Brood, CT::Queen}, out);
            break;
        case F::QUEEN: {
            const Ant* q = col ? col->queen : nullptr;
            if (q && q->alive) {
                for (int dy = -2; dy <= 2; dy++)
                    for (int dx = -3; dx <= 3; dx++) {
                        const int x = q->x + dx, y = q->y + dy;
                        if (w.inb(x, y)) out.push_back(y * W + x);
                    }
            } else {
                chamberSources({CT::Queen}, out);
            }
            break;
        }
        case F::MIDDEN:
            if (!chamberSources({CT::Midden}, out)) {
                if (!nest.entrances.empty()) {
                    const Entrance& e = nest.entrances[0];
                    for (int dx = 22; dx <= 34; dx++)
                        for (int s : {-1, 1}) {
                            const int x = e.x + dx * s;
                            if (x > 1 && x < W - 1) out.push_back(w.groundAir(x) * W + x);
                        }
                }
            }
            break;
        case F::DIG:
            out = nest.workCells;
            break;
        case F::NEST:
            if (!chamberSources({CT::Rest, CT::Brood, CT::Queen}, out)) chamberSources({CT::Food}, out);
            break;
        case F::TRASH:
            if (col) out = col->trashWork;
            break;
        case F::THREAT:
            if (sim.creatures) {
                for (const Creature& c : sim.creatures->list) {
                    if (!c.alive || !c.threat) continue;
                    for (int dy = -3; dy <= 3; dy++)
                        for (int dx = -3; dx <= 3; dx++) {
                            const int x = js::toInt32(c.x) + dx, y = js::toInt32(c.y) + dy;
                            if (w.inb(x, y)) out.push_back(y * W + x);
                        }
                }
            }
            break;
        case F::PICKUP:
            if (col) out = col->pickupWork;
            break;
        case F::GRAIN: {
            // next to actual stored food items (wherever they ended up)
            if (!col) break;
            const auto& fc = col->foodCells;
            const size_t n = fc.size(), step = std::max<size_t>(1, n / 500);
            for (size_t k = 0; k < n; k += step) {
                const int i = fc[k];
                for (int d = 0; d < 8; d++) {
                    const int j = i + NAV_DY[d] * W + NAV_DX[d];
                    if (w.mat[j] == M::AIR) out.push_back(j);
                }
            }
            break;
        }
        case F::EDGE_L:
        case F::EDGE_R: {
            // the far left / right edge of the world: used for any long walk across the surface
            const int xs[3] = {f == F::EDGE_L ? 1 : W - 4, f == F::EDGE_L ? 2 : W - 3, f == F::EDGE_L ? 3 : W - 2};
            for (int x : xs) {
                out.push_back(w.groundAir(x) * W + x);
                for (int y = 1; y < w.H - 1; y++)
                    if (w.mat[y * W + x] == M::AIR && w.bg[y * W + x] == 0) out.push_back(y * W + x);
            }
            break;
        }
        case F::DUMP: {
            // spoil heaps a few cells either side of each entrance (they grow into mounds).
            // Never dump uphill of the hole: the pile would slide straight back in. As a mound grows
            // taller than the entrance mouth the dump spots move outward, leaving a crater ring.
            const int pop = col ? col->population() : 0;
            const double reach = 16 + std::min(18.0, pop * 0.03);
            for (const Entrance& e : nest.entrances) {
                const int mouth = w.surf[size_t(e.x)] - 1;
                for (int s : {-1, 1}) {
                    int found = 0;
                    for (int dx = 8; dx <= 90 && (dx <= reach || found < 3); dx++) {
                        const int x = e.x + dx * s;
                        if (x <= 1 || x >= W - 1) break;
                        const int gy = w.groundAir(x);
                        if (gy < mouth - 4) continue;
                        out.push_back(gy * W + x);
                        found++;
                    }
                }
            }
            break;
        }
        default:
            break;
    }
    return out;
}

void Nav::compute(int f) {
    const World& w = *sim.world;
    const int W = w.W, N = w.N;
    const auto& mat = w.mat;
    auto& dist = fields[size_t(f)];
    // back to "unknown": only the cells the previous search of this field set (much less than the grid)
    auto& touched = touched_[size_t(f)];
    for (int i : touched) dist[size_t(i)] = NAV_UNKNOWN;
    touched.clear();
    int head = 0, tail = 0;
    const std::vector<int> src = sources(f);
    for (int i : src) {
        if (i < 0 || i >= N || dist[size_t(i)] != NAV_UNKNOWN) continue;
        if (!navWalkable(w, i)) continue;
        dist[size_t(i)] = 0;
        touched.push_back(i);
        q_[size_t(tail++)] = i;
    }
    srcCount[size_t(f)] = tail;
    while (head < tail) {
        const int i = q_[size_t(head++)];
        const uint16_t nd = uint16_t(dist[size_t(i)] + 1);
        const int x = i % W;
        for (int k = 0; k < 8; k++) {
            const int nx = x + NAV_DX[k];
            if (nx < 0 || nx >= W) continue;
            const int j = i + NAV_DY[k] * W + NAV_DX[k];
            if (j < 0 || j >= N || dist[size_t(j)] != NAV_UNKNOWN) continue;
            if (!navWalkable(w, j)) { dist[size_t(j)] = NAV_UNREACH; touched.push_back(j); continue; }
            // no squeezing diagonally between two solid cells
            if (NAV_DX[k] != 0 && NAV_DY[k] != 0 && mat[i + NAV_DX[k]] != M::AIR && mat[i + NAV_DY[k] * W] != M::AIR) continue;
            dist[size_t(j)] = nd;
            touched.push_back(j);
            q_[size_t(tail++)] = j;
        }
    }
}

int Nav::step(int f, int x, int y, Rng& rng) const {
    const World& w = *sim.world;
    const int W = w.W;
    const auto& mat = w.mat;
    const auto& dist = fields[size_t(f)];
    const int i = y * W + x;
    const uint16_t cur = dist[size_t(i)];
    uint16_t best = cur >= NAV_UNREACH ? NAV_UNREACH : cur;
    int pick = -1, ties = 0;
    const int start = int(rng.u32() & 7);
    for (int kk = 0; kk < 8; kk++) {
        const int k = (kk + start) & 7;
        const int nx = x + NAV_DX[k];
        if (nx < 0 || nx >= W) continue;
        const int j = i + NAV_DY[k] * W + NAV_DX[k];
        if (j < 0 || j >= w.N || mat[j] != M::AIR) continue;
        const uint16_t d = dist[size_t(j)];
        if (d < best) { best = d; pick = j; ties = 1; }
        else if (d == best && pick >= 0 && d < cur) { ties++; if (rng.integer(ties) == 0) pick = j; }
    }
    return pick;
}

} // namespace ant
