#include "sim/Physics.h"

#include <algorithm>
#include <array>

#include "core/JsMath.h"
#include "core/Parallel.h"
#include "sim/Materials.h"
#include "sim/Sim.h"
#include "sim/Story.h"
#include "sim/Weather.h"
#include "sim/World.h"

namespace ant {

namespace {

constexpr int MOIST_DIV = 16;     // each soil cell gets a moisture update every 16 ticks
constexpr int ABSORB = 56;        // moisture added when a water cell soaks into soil
constexpr int DISP = 4;           // horizontal water flow per tick

// 0 = static, 1 = water, 2 = granular (256 entries so any byte is a safe index)
const std::array<uint8_t, 256>& dyn() {
    static const std::array<uint8_t, 256> d = [] {
        std::array<uint8_t, 256> t{};
        t[M::WATER] = 1;
        for (int m = 0; m < M::COUNT; m++) if (MP.granular[size_t(m)]) t[size_t(m)] = 2;
        return t;
    }();
    return d;
}

} // namespace

Physics::Physics(Sim& s) : sim(s), world(*s.world), run_(size_t(world.CW) * world.CH, 0) {}

double Physics::rnd() { return sim.fast.next(); }

void Physics::stepCells() {
    World& w = world;
    const int W = w.W, H = w.H, CW = w.CW, CH = w.CH;
    auto& chunk = w.chunk;
    const auto& mat = w.mat;
    const auto& DYN = dyn();
    tickN++;
    const uint8_t sv = uint8_t(tickN & 255) ? uint8_t(tickN & 255) : uint8_t(1);
    sv_ = sv;
    for (size_t c = 0; c < chunk.size(); c++) {
        if (chunk[c] > 0) { run_[c] = 1; chunk[c]--; }
        else run_[c] = 0;
    }
    const int64_t t = tickN;
    for (int cy = CH - 1; cy >= 0; cy--) {
        bool any = false;
        const int rowBase = cy * CW;
        for (int cx = 0; cx < CW; cx++) if (run_[size_t(rowBase + cx)]) { any = true; break; }
        if (!any) continue;
        const int yTop = cy * 32, yBot = std::min(H - 1, yTop + 31);
        for (int y = yBot; y >= yTop; y--) {
            const bool ltr = ((y ^ t) & 1) == 0;
            for (int k = 0; k < CW; k++) {
                const int cx = ltr ? k : CW - 1 - k;
                if (!run_[size_t(rowBase + cx)]) continue;
                const int xs = cx * 32, xe = std::min(W, xs + 32);
                const int row = y * W;
                if (ltr) {
                    for (int x = xs; x < xe; x++) {
                        const int i = row + x;
                        const uint8_t d = DYN[mat[i]];
                        if (d && w.stamp[i] != sv) { if (d == 1) water(i, x, y); else grain(i, x, y); }
                    }
                } else {
                    for (int x = xe - 1; x >= xs; x--) {
                        const int i = row + x;
                        const uint8_t d = DYN[mat[i]];
                        if (d && w.stamp[i] != sv) { if (d == 1) water(i, x, y); else grain(i, x, y); }
                    }
                }
            }
        }
    }
}

void Physics::move(int i, int j) {
    World& w = world;
    auto& mat = w.mat; auto& sub = w.sub; auto& moist = w.moist;
    const uint8_t m = mat[i], s = sub[i], mo = moist[i];
    mat[i] = mat[j]; sub[i] = sub[j]; moist[i] = moist[j];
    mat[j] = m; sub[j] = s; moist[j] = mo;
    w.stamp[j] = sv_;
    w.stamp[i] = sv_;
    w.wakeI(i); w.wakeI(j);
    if (i >= w.W) w.wakeI(i - w.W);
    w.version++;
}

void Physics::grain(int i, int x, int y) {
    World& w = world;
    const int W = w.W;
    const auto& mat = w.mat;
    if (y >= w.H - 1) return;
    const int b = i + W;
    const uint8_t mb = mat[b];
    if (mb == M::AIR) { move(i, b); return; }
    if (mb == M::WATER) { if (rnd() < 0.45) move(i, b); return; }
    const uint8_t m = mat[i];
    double slide = MP.slide[m];
    if (m == M::LOOSE) {
        const int mo = w.moist[i];
        slide = mo < 40 ? 0.85 : mo < 170 ? 0.22 : mo < 220 ? 0.5 : 0.95;
    }
    if (rnd() > slide) return;
    const int dir = rnd() < 0.5 ? -1 : 1;
    for (int k = 0; k < 2; k++) {
        const int d = k ? -dir : dir;
        const int nx = x + d;
        if (nx < 0 || nx >= W) continue;
        const uint8_t ms = mat[i + d], md = mat[b + d];
        if ((md == M::AIR || md == M::WATER) && (ms == M::AIR || ms == M::WATER)) { move(i, b + d); return; }
    }
    // saturated mud creeps sideways
    if (m == M::LOOSE && w.moist[i] > 228 && rnd() < 0.12) {
        const int nx = x + dir;
        if (nx >= 0 && nx < W && mat[i + dir] == M::AIR && MP.solid[mat[b + dir]]) move(i, i + dir);
    }
}

bool Physics::absorb(int i, int j) {
    World& w = world;
    const uint8_t m = w.mat[j];
    if (!MP.moistHold[m] || w.moist[j] > 250) return false;
    if (rnd() < MP.perm[m] * 0.3) {
        w.moist[j] = uint8_t(std::min(255, w.moist[j] + ABSORB));
        w.mat[i] = M::AIR; w.sub[i] = 0; w.moist[i] = 0;
        w.wakeI(i);
        if (i >= w.W) w.wakeI(i - w.W);
        w.version++;
        return true;
    }
    return false;
}

void Physics::water(int i, int x, int y) {
    World& w = world;
    const int W = w.W, H = w.H;
    auto& mat = w.mat;
    auto& sub = w.sub;
    if (y < H - 1) {
        const int b = i + W;
        if (mat[b] == M::AIR) { move(i, b); return; }
        if (absorb(i, b)) return;
    }
    if (x > 0 && absorb(i, i - 1)) return;
    if (x < W - 1 && absorb(i, i + 1)) return;
    const int dir = (sub[i] & 1) ? 1 : -1;
    if (y < H - 1) {
        const int b = i + W;
        for (int k = 0; k < 2; k++) {
            const int d = k ? -dir : dir, nx = x + d;
            if (nx < 0 || nx >= W) continue;
            if (mat[b + d] == M::AIR && mat[i + d] == M::AIR) {
                move(i, b + d);
                sub[b + d] = d > 0 ? 1 : 0;
                return;
            }
        }
    }
    // spread sideways
    int target = -1, tx = x;
    for (int k = 1; k <= DISP; k++) {
        const int nx = x + dir * k;
        if (nx < 0 || nx >= W) break;
        const int j = i + dir * k;
        if (mat[j] != M::AIR) break;
        target = j; tx = nx;
        if (y < H - 1 && mat[j + W] == M::AIR) break;
    }
    if (target >= 0) {
        move(i, target);
        sub[target] = dir > 0 ? 1 : 0;
        // erosion of the bed / banks by moving water
        if (rnd() < 0.02) erodeAround(tx, y);
        return;
    }
    sub[i] ^= 1;
    // evaporation from open water
    if (y > 0 && mat[i - W] == M::AIR && w.bg[i - W] == 0 && rnd() < evapWater_) {
        mat[i] = M::AIR; sub[i] = 0; w.wakeI(i);
    }
}

void Physics::erodeAround(int x, int y) {
    World& w = world;
    const int W = w.W;
    const int cand[5][2] = {{x, y + 1}, {x - 1, y}, {x + 1, y}, {x - 1, y + 1}, {x + 1, y + 1}};
    const auto& c = cand[int(rnd() * 5)];
    const int cx = c[0], cy = c[1];
    if (!w.inb(cx, cy)) return;
    const int j = cy * W + cx;
    const uint8_t m = w.mat[j];
    if (MP.soil[m] && rnd() < MP.erode[m] * 0.12 * (w.moist[j] > 200 ? 2 : 1)) {
        w.mat[j] = M::LOOSE; w.sub[j] = m; w.moist[j] = 255;
        w.wakeI(j); w.version++;
    }
}

// Slow pass over a slice of rows: drainage, diffusion, seepage, evaporation, collapse, decay.
void Physics::moisturePass() {
    const auto& moistHold = MP.moistHold; const auto& soilT = MP.soil; const auto& perm = MP.perm;
    const auto& fieldCap = MP.fieldCap; const auto& solidT = MP.solid;
    World& w = world;
    const int W = w.W, H = w.H;
    // raw pointers: byte stores may alias anything, so through the Grid objects every store would
    // force their data pointers to be reloaded
    uint8_t* const mat = w.mat.data();
    uint8_t* const sub = w.sub.data();
    uint8_t* const moist = w.moist.data();
    const uint8_t* const bg = w.bg.data();
    const uint8_t* const flags = w.flags.data();
    const int phase = int(tickN % MOIST_DIV);
    const Weather& weather = *sim.weather;
    const double evapS = weather.evapSoil();
    evapWater_ = weather.evapWater();
    const double temp = weather.temp;
    const double wt = w.waterTable - seasonalWT;
    const double cmul = collapseMul;
    // wet food goes mouldy in about a day (a dry-lined granary slows that a lot)
    const double rotP = sim.colonyHas("granary") ? 0.0003 : 0.0018;
    const int yStart = std::max(1, w.minSurf - 60);
    // The rows of one pass are 16 apart: each reads its own row and the ones just above and below,
    // and writes only its own row and the one below, so rows never touch each other's cells and run
    // in parallel. Each row draws from its own random stream (seeded per pass), and wake-ups and
    // cave-ins are collected per row and applied afterwards in row order: the result doesn't
    // depend on how many threads ran.
    rows_.clear();
    for (int y = yStart + ((phase - yStart % MOIST_DIV + MOIST_DIV) % MOIST_DIV); y < H - 1; y += MOIST_DIV) rows_.push_back(y);
    if (rowOut_.size() < rows_.size()) rowOut_.resize(rows_.size());
    const uint64_t passSeed = (uint64_t(sim.fast.u32()) << 32) | sim.fast.u32();
    parallel::forEach(int(rows_.size()), [&](int r) {
        const int y = rows_[size_t(r)];
        RowOut& out = rowOut_[size_t(r)];
        out.wakes.clear(); out.collapses.clear(); out.version = 0;
        FastRng rng = rowRng(passSeed, r);
        auto rnd = [&rng]() { return rng.next(); };
        const int row = y * W;
        const bool belowWT = y >= wt;
        // Neighbouring cells exchange moisture, so each cell reads values the previous one just
        // wrote. Those are handed over in registers instead of being re-read from memory, which
        // keeps the CPU from waiting on the store before every cell. (-1 = not known.)
        int carryHere = -1;   // moist[i] as the previous cell left it
        int carryLeft = -1;   // moist[i - 1] as the previous cell wrote it
        for (int x = 1; x < W - 1; x++) {
            const int i = row + x;
            const uint8_t m = mat[i];
            const int here = carryHere, left = carryLeft;
            carryHere = carryLeft = -1;
            if (m == M::AIR) continue;
            if (moistHold[m]) {
                int mo = here >= 0 ? here : moist[i];
                const int b = i + W;
                const uint8_t mb = mat[b];
                if (belowWT) {
                    mo = 255;
                    // springs: groundwater pushes into open tunnels
                    if ((mat[i - 1] == M::AIR || mat[i + 1] == M::AIR || mb == M::AIR) && rnd() < 0.06) {
                        const int side = rnd() < 0.5 ? i - 1 : i + 1;
                        if (mat[side] == M::AIR && bg[side] == 1) { mat[side] = M::WATER; sub[side] = 0; out.wakes.push_back(side); out.version++; }
                        else if (mat[b] == M::AIR && bg[b] == 1) { mat[b] = M::WATER; sub[b] = 0; out.wakes.push_back(b); out.version++; }
                    }
                } else {
                    const int fc = fieldCap[m == M::LOOSE ? (soilT[sub[i]] ? sub[i] : M::SAND) : m];
                    const double pm = perm[m];
                    if (mo > fc) {
                        if (moistHold[mb]) {
                            const int cap = 255 - moist[b];
                            if (cap > 0) {
                                int t = js::toInt32((mo - fc) * std::min(pm, double(perm[mb])) * 0.7);
                                if (t < 1) t = 1;
                                if (t > cap) t = cap;
                                moist[b] = uint8_t(moist[b] + t); mo -= t;
                            }
                        } else if (mb == M::AIR && bg[b] == 1 && mo > 212 && rnd() < pm * 0.12) {
                            mat[b] = M::WATER; sub[b] = 0; mo -= 50; out.wakes.push_back(b); out.version++;
                        }
                    }
                    // lateral equalisation
                    const int sd = ((x + tickN) & 1) ? 1 : -1;
                    const int j = i + sd;
                    const uint8_t mj = mat[j];
                    if (moistHold[mj]) {
                        const int mjv = sd < 0 && left >= 0 ? left : moist[j];
                        int nv = mjv;
                        const int diff = mo - mjv;
                        if (diff > 6) {
                            const int t = std::max(1, js::toInt32(diff * std::min(pm, double(perm[mj])) * 0.5));
                            nv = uint8_t(mjv + t); mo -= t;
                            moist[j] = uint8_t(nv);
                        } else if (diff < -40 && mjv > 150) {
                            // capillary wicking from a wetter neighbour
                            const int t = std::max(1, js::toInt32(-diff * 0.05));
                            nv = uint8_t(mjv - t); mo += t;
                            moist[j] = uint8_t(nv);
                        }
                        if (sd > 0) carryHere = nv;
                    } else if (mj == M::AIR && bg[j] == 1 && mo > 236 && rnd() < pm * 0.08) {
                        mat[j] = M::WATER; sub[j] = 0; mo -= 50; out.wakes.push_back(j); out.version++;
                    }
                    // evaporation at the open surface; tunnel walls dry slowly
                    const int a = i - W;
                    if (mat[a] == M::AIR) {
                        if (bg[a] == 0) { if (rnd() < evapS) mo -= 1 + (mo > 200 ? 1 : 0); }
                        else if (rnd() < 0.03) mo -= 1;
                    }
                    if (mo < 0) mo = 0;
                }
                moist[i] = uint8_t(mo);
                carryLeft = uint8_t(mo);

                // cave-ins: unsupported soil, made weak by drought or saturation
                if (soilT[m] && (mb == M::AIR || mb == M::WATER)) {
                    double p = MP.stab[m] * cmul;
                    p *= mo < 30 ? 1.0 : mo < 170 ? 0.15 : mo < 215 ? 1.2 : mo < 240 ? 10 : 60;
                    const int span = 1 + (solidT[mat[b - 1]] ? 0 : 1) + (solidT[mat[b + 1]] ? 0 : 1);
                    p *= span == 1 ? 0.35 : span == 2 ? 0.8 : 1.3;
                    if (flags[i] & Flag::REINF) p *= 0.35;
                    if (rnd() < p) collapseRow(i, m, out);
                } else if (soilT[m] && ((mat[i - 1] == M::AIR && bg[i - 1]) || (mat[i + 1] == M::AIR && bg[i + 1]))) {
                    // wall slump into an open side
                    if (rnd() < MP.stab[m] * cmul * 0.12 * (mo > 230 ? 40 : mo < 30 ? 1 : 0.1)) collapseRow(i, m, out);
                } else if (m == M::LOOSE && mo > (bg[i] ? 30 : 8) && mo < 210 && rnd() < (bg[i] ? 0.0008 : 0.006)) {
                    // old loose soil slowly compacts
                    if (solidT[mb] && solidT[mat[b - 1]] && solidT[mat[b + 1]] && soilT[sub[i]]) {
                        mat[i] = sub[i]; sub[i] = 0;
                    }
                }
                continue;
            }
            // non-soil materials
            switch (m) {
                case M::SNOW:
                    if (temp > 0.5 && rnd() < 0.004 * temp) { mat[i] = M::WATER; out.wakes.push_back(i); out.version++; }
                    break;
                case M::ICE:
                    if (temp > 0.5 && rnd() < 0.006 * temp) { mat[i] = M::WATER; out.wakes.push_back(i); out.version++; }
                    break;
                case M::WATER:
                    if (temp < -1 && bg[i] == 0 && mat[i - W] == M::AIR && rnd() < 0.08) { mat[i] = M::ICE; out.version++; }
                    break;
                case M::FOOD: {
                    const bool wet = mat[i + W] == M::WATER || mat[i - 1] == M::WATER || mat[i + 1] == M::WATER ||
                                     moist[i + W] > 215 || moist[i - 1] > 225 || moist[i + 1] > 225;
                    if (wet && rnd() < rotP) { mat[i] = M::WASTE; sub[i] = 0; out.version++; }
                    else if (bg[i] == 0 && sub[i] != FoodT::SEED && sub[i] != FoodT::GRAIN && rnd() < 0.0012) {
                        mat[i] = M::AIR; out.wakes.push_back(i); out.version++;   // scavenged / rotted away outside
                    }
                    break;
                }
                case M::CORPSE:
                    if (rnd() < 0.0005) { mat[i] = bg[i] ? M::LOOSE : M::AIR; sub[i] = M::TOPSOIL; out.wakes.push_back(i); out.version++; }
                    break;
                case M::WASTE:
                    if (rnd() < 0.00025) { mat[i] = bg[i] ? M::LOOSE : M::AIR; sub[i] = M::TOPSOIL; out.wakes.push_back(i); out.version++; }
                    break;
                case M::LITTER:
                    if (rnd() < 0.0004 * (moist[i + W] > 150 ? 3 : 1)) { mat[i] = M::AIR; out.wakes.push_back(i); out.version++; }
                    break;
                default:
                    break;
            }
        }
    });
    for (size_t r = 0; r < rows_.size(); r++) {
        const RowOut& out = rowOut_[r];
        for (int i : out.wakes) w.wakeI(i);
        w.version += out.version;
        for (int i : out.collapses) {
            collapses++;
            recentCollapses++;
            if (sim.storyKeeper) sim.storyKeeper->caveIn(i);
        }
    }
}

// Unsupported soil gives way (inside a parallel row: the counters and the story come afterwards).
void Physics::collapseRow(int i, uint8_t m, RowOut& out) {
    world.mat[i] = M::LOOSE;
    world.sub[i] = m;
    out.wakes.push_back(i);
    out.version++;
    out.collapses.push_back(i);
}

// A row's own random stream: splitmix64 of the pass seed and the row number.
FastRng Physics::rowRng(uint64_t passSeed, int row) {
    uint64_t z = passSeed + 0x9E3779B97F4A7C15ull * uint64_t(row + 1);
    std::array<uint32_t, 4> s{};
    for (auto& v : s) {
        z += 0x9E3779B97F4A7C15ull;
        uint64_t x = z;
        x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
        x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
        v = uint32_t(x ^ (x >> 31));
    }
    return FastRng(s);
}

} // namespace ant
