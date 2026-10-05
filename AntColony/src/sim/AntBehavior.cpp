// Ant behaviour: movement, survival (drowning, burial, exposure) and the task behaviours
// (port of ants.js).
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

#include "core/JsMath.h"
#include "core/Rng.h"
#include "sim/Colony.h"
#include "sim/Creatures.h"
#include "sim/Data.h"
#include "sim/Nav.h"
#include "sim/Nest.h"
#include "sim/Sim.h"
#include "sim/Story.h"
#include "sim/Weather.h"
#include "sim/World.h"

namespace ant {

namespace {

enum class R { Arrived = 1, Moved, Wait, Stuck, Unreach };
constexpr int DROWN = 1400;   // ticks underwater before drowning (~4 in-game hours)

// materials diggers remove (stored food and refuse are left for nurses / cleaners)
const std::array<uint8_t, 256>& digT() {
    static const std::array<uint8_t, 256> t = [] {
        std::array<uint8_t, 256> d{};
        for (int m = 0; m < M::COUNT; m++)
            d[size_t(m)] = MP.solid[size_t(m)] && MP.dig[size_t(m)] && m != M::FOOD && m != M::CORPSE && m != M::WASTE ? 1 : 0;
        return d;
    }();
    return t;
}

int jsSign(double v) { return v > 0 ? 1 : v < 0 ? -1 : 0; }
int headingDir(double hy, double hx) { return (js::toInt32(js::round(std::atan2(hy, hx) / (std::numbers::pi / 8))) + 16) & 15; }
int idx(const World& w, const Ant& a) { return a.y * w.W + a.x; }
bool outside(const Ant& a, const World& w) { return w.bg[idx(w, a)] == 0; }

// ---- movement primitives -------------------------------------------------------------------
void moveTo(Ant& a, int j, int W) {
    const int nx = j % W, ny = j / W;
    const int dx = nx - a.x, dy = ny - a.y;
    a.hx = a.hx * 0.55 + dx * 0.45;
    a.hy = a.hy * 0.55 + dy * 0.45;
    a.x = nx; a.y = ny;
    a.frame ^= 1;
    a.dir = headingDir(a.hy, a.hx);
}

void wander(Ant& a, const World& w, Rng& rng, bool keepDir = false) {
    const int W = w.W, i = idx(w, a);
    int pick = -1;
    double bestS = -1e9;
    for (int k = 0; k < 8; k++) {
        const int nx = a.x + NAV_DX[k], ny = a.y + NAV_DY[k];
        if (!w.inb(nx, ny)) continue;
        const int j = i + NAV_DY[k] * W + NAV_DX[k];
        if (!navWalkable(w, j)) continue;
        const double s = rng.next() + (NAV_DX[k] * a.hx + NAV_DY[k] * a.hy) * (keepDir ? 1.2 : 0.4);
        if (s > bestS) { bestS = s; pick = j; }
    }
    if (pick >= 0) moveTo(a, pick, W);
}

R goField(Ant& a, int f, Sim& sim) {
    const Nav& nav = *sim.nav;
    const World& w = *sim.world;
    const uint16_t d = nav.dist(f, idx(w, a));
    if (d == 0) return R::Arrived;
    if (!a.canStep) return R::Wait;
    if (d >= NAV_UNREACH) { wander(a, w, sim.rand); return R::Unreach; }
    const int j = nav.step(f, a.x, a.y, sim.rand);
    if (j < 0) { a.stuck++; wander(a, w, sim.rand); return R::Stuck; }
    a.stuck = 0;
    moveTo(a, j, w.W);
    return R::Moved;
}

// Greedy walk across the surface toward tx (climbs over bumps)
void walkTo(Ant& a, int tx, const World& w, Rng& rng) {
    if (!a.canStep) return;
    const int W = w.W, i = idx(w, a);
    int pick = -1;
    double bestS = std::abs(a.x - tx) + 0.6;
    for (int k = 0; k < 8; k++) {
        const int nx = a.x + NAV_DX[k], ny = a.y + NAV_DY[k];
        if (!w.inb(nx, ny)) continue;
        const int j = i + NAV_DY[k] * W + NAV_DX[k];
        if (!navWalkable(w, j)) continue;
        const double ground = MP.solid[w.mat[j + W]] ? 0 : 0.45;
        const double back = (nx - a.x) * a.hx < 0 ? 0.25 : 0;
        // don't drop back down a hole / nest entrance while walking on the surface
        const double hole = w.bg[j] == 1 && w.bg[i] == 0 ? 1.5 : 0;
        const double s = std::abs(nx - tx) + ground + back + hole + rng.next() * 0.3;
        if (s < bestS) { bestS = s; pick = j; }
    }
    if (pick >= 0) { moveTo(a, pick, W); a.stuck = 0; }
    else { a.stuck++; wander(a, w, rng); }
}

// Long walks across the surface follow the "toward the left/right edge" flow fields, which know
// how to climb mounds, skirt holes and get round rocks. Only the last few cells are greedy.
R travelX(Ant& a, int tx, Sim& sim) {
    if (std::abs(a.x - tx) <= 3) { walkTo(a, tx, *sim.world, sim.rand); return R::Moved; }
    return goField(a, tx < a.x ? F::EDGE_L : F::EDGE_R, sim);
}

void swim(Ant& a, const World& w, Rng& rng) {
    const int W = w.W, i = idx(w, a);
    // float upward / toward air
    static const int OPTS[5][2] = {{0, -1}, {-1, -1}, {1, -1}, {-1, 0}, {1, 0}};
    for (const auto& o : OPTS) {
        if (rng.chance(0.3)) continue;
        const int nx = a.x + o[0], ny = a.y + o[1];
        if (!w.inb(nx, ny)) continue;
        const int j = i + o[1] * W + o[0];
        const uint8_t m = w.mat[j];
        if (m == M::AIR || m == M::WATER) { moveTo(a, j, W); return; }
    }
}

bool escape(Ant& a, World& w, Rng& rng) {
    const int W = w.W, i = idx(w, a);
    static const int ORDER[8][2] = {{0, -1}, {-1, -1}, {1, -1}, {-1, 0}, {1, 0}, {-1, 1}, {1, 1}, {0, 1}};
    for (const auto& o : ORDER) {
        const int nx = a.x + o[0], ny = a.y + o[1];
        if (!w.inb(nx, ny)) continue;
        if (w.mat[i + o[1] * W + o[0]] == M::AIR) { a.x = nx; a.y = ny; return true; }
    }
    // dig upward through loose material
    if (rng.chance(0.02) && a.y > 0) {
        const int j = i - W;
        if (MP.granular[w.mat[j]]) { w.set(j, M::AIR, 0); a.y--; return true; }
    }
    return false;
}

const Entrance* nearestEntrance(const Ant& a, const Sim& sim) {
    const Entrance* best = nullptr;
    int bd = 1000000000;
    for (const Entrance& e : sim.nest->entrances) {
        const int d = std::abs(e.x - a.x);
        if (d < bd) { bd = d; best = &e; }
    }
    return best;
}

// chew through one cell of soil toward the nearest entrance (or upward)
void digOut(Ant& a, Sim& sim) {
    World& w = *sim.world;
    const int W = w.W;
    const Entrance* e = nearestEntrance(a, sim);
    const int sx = e ? jsSign(e->x - a.x) : 0;
    const int order[6][2] = {{sx, -1}, {0, -1}, {sx, 0}, {-sx, -1}, {-sx, 0}, {sx ? sx : 1, 1}};
    for (const auto& o : order) {
        const int x = a.x + o[0], y = a.y + o[1];
        if (!w.inb(x, y)) continue;
        const int j = y * W + x;
        const uint8_t m = w.mat[j];
        if (MP.solid[m] && MP.dig[m] && m != M::ROCK) {
            w.set(j, M::AIR, 0);
            a.x = x; a.y = y;
            return;
        }
    }
}

// put whatever we carry into the world at (or next to) our cell
bool dropCarried(Ant& a, Sim& sim, uint8_t asMat) {
    World& w = *sim.world;
    const int W = w.W;
    static const int CANDS[6][2] = {{0, 0}, {0, -1}, {-1, 0}, {1, 0}, {-1, -1}, {1, -1}};
    for (const auto& c : CANDS) {
        const int x = a.x + c[0], y = a.y + c[1];
        if (!w.inb(x, y)) continue;
        const int i = y * W + x;
        if (w.mat[i] != M::AIR) continue;
        w.set(i, asMat, a.carrySub);
        if (asMat == M::LOOSE) w.moist[i] = a.carryMoist;
        a.carry = Carry::NONE; a.carryRef = 0;
        return true;
    }
    return false;
}

// one step to a random walkable cell inside the chamber we're standing in, preferring the far side
void wanderInChamber(Ant& a, Sim& sim) {
    const World& w = *sim.world;
    const int W = w.W;
    const Nest& nest = *sim.nest;
    const int here = nest.chamberMap[idx(w, a)];
    int pick = -1;
    double best = -1e9;
    for (int k = 0; k < 8; k++) {
        const int nx = a.x + NAV_DX[k], ny = a.y + NAV_DY[k];
        if (!w.inb(nx, ny)) continue;
        const int j = ny * W + nx;
        if (!navWalkable(w, j) || (here && nest.chamberMap[j] != here)) continue;
        const double s = sim.rand.next() + NAV_DX[k] * a.hx * 0.6 + NAV_DY[k] * 0.3;
        if (s > best) { best = s; pick = j; }
    }
    if (pick >= 0) moveTo(a, pick, W);
}

void layTrail(Ant& a, Sim& sim) {
    World& w = *sim.world;
    const int i = idx(w, a);
    if (a.trail > 0.02) {
        if (double(w.pher[i]) < a.trail) w.pher[i] = float(a.trail);
        if (a.canStep) a.trail *= 0.992;
    }
}

// ---- behaviours ----------------------------------------------------------------------------
void rest(Ant& a, Colony& col, Sim& sim);

void deliverFood(Ant& a, Colony& col, Sim& sim) {
    const World& w = *sim.world;
    const R r = goField(a, F::FOOD, sim);
    if (outside(a, w)) layTrail(a, sim);
    if (r == R::Arrived) {
        // walk a few steps into the granary so the doorway doesn't get blocked by the pile
        if (a.dropWalk < 0) a.dropWalk = sim.rand.irange(2, 9);
        if (a.dropWalk > 0) {
            if (a.canStep) { a.dropWalk--; wanderInChamber(a, sim); }
            return;
        }
        if (dropCarried(a, sim, M::FOOD)) {
            col.stats.foodIn++;
            a.state = AntState::None; a.dropWalk = -1;
        } else if (a.canStep) {
            wander(a, w, sim.rand);
        }
    } else if (r == R::Unreach && outside(a, w)) {
        if (const Entrance* e = nearestEntrance(a, sim)) travelX(a, e->x, sim);
    }
}

void deliverTrash(Ant& a, Sim& sim) {
    const R r = goField(a, F::MIDDEN, sim);
    if (r == R::Arrived || (r == R::Unreach && a.stuck > 40)) dropCarried(a, sim, a.carryMat);
}

void dumpDirt(Ant& a, Sim& sim) {
    const World& w = *sim.world;
    const R r = goField(a, F::DUMP, sim);
    const uint16_t d = sim.nav->dist(F::DUMP, idx(w, a));
    if (r == R::Arrived || (d <= 3 && outside(a, w) && sim.rand.chance(0.04))) {
        if (dropCarried(a, sim, a.carryMat)) { a.stuck = 0; return; }
    }
    if (r == R::Moved) {
        a.timer = 0;
    } else if (r == R::Unreach || a.stuck > 80) {
        // can't get out for a long while (plugged / flooded): stash it in the midden
        a.timer++;
        if (a.timer > 150) {
            const R r2 = goField(a, F::MIDDEN, sim);
            if (r2 == R::Arrived || a.timer > 600) { dropCarried(a, sim, a.carryMat); a.stuck = 0; a.timer = 0; }
        }
    }
}

void carryBrood(Ant& a, Colony& col, Sim& sim) {
    const R r = goField(a, F::BROOD, sim);
    Brood* b = a.carryRef ? col.broodById(a.carryRef) : nullptr;
    if (!b || !b->alive) { a.carry = Carry::NONE; a.carryRef = 0; return; }
    b->x = a.x; b->y = a.y;
    const Chamber* ch = sim.nest->chamberAt(a.x, a.y);
    const bool inBrood = ch && ch->type == ChamberType::Brood;
    if (r == R::Arrived || inBrood || (r == R::Unreach && a.stuck > 30)) {
        col.placeBrood(*b, a.x, a.y, inBrood ? ch : nullptr);
        a.carry = Carry::NONE; a.carryRef = 0;
    }
}

bool handleCarry(Ant& a, Colony& col, Sim& sim) {
    if (a.carry == Carry::FOOD) { deliverFood(a, col, sim); return true; }
    if (a.carry == Carry::TRASH) { deliverTrash(a, sim); return true; }
    if (a.carry == Carry::DIRT) { dumpDirt(a, sim); return true; }
    if (a.carry == Carry::BROOD) { carryBrood(a, col, sim); return true; }
    return false;
}

void excavate(Ant& a, int t, Sim& sim) {
    World& w = *sim.world;
    const uint8_t m = w.mat[t];
    a.digT = 0; a.target = -1;
    if (m == M::FOOD) { a.carry = Carry::FOOD; a.carrySub = w.sub[t]; }
    else if (m == M::CORPSE || m == M::WASTE) { a.carry = Carry::TRASH; a.carryMat = m; a.carrySub = w.sub[t]; }
    else {
        a.carry = Carry::DIRT;
        if (m == M::LOOSE) { a.carryMat = M::LOOSE; a.carrySub = w.sub[t]; }
        else if (MP.soil[m]) { a.carryMat = M::LOOSE; a.carrySub = m; }
        else { a.carryMat = m; a.carrySub = w.sub[t]; }
        a.carryMoist = w.moist[t];
    }
    w.set(t, M::AIR, 0);
    w.moist[t] = 0;
    // freshly dug walls get packed if the colony knows how
    if (sim.colony->has(Up::Walls)) {
        for (int k = 0; k < 8; k++) {
            const int j = t + NAV_DY[k] * w.W + NAV_DX[k];
            if (MP.soil[w.mat[j]]) w.flags[j] |= Flag::REINF;
        }
    }
}

void dig(Ant& a, Colony& col, Sim& sim) {
    if (a.carry) { handleCarry(a, col, sim); return; }
    World& w = *sim.world;
    const int W = w.W;
    const int i = idx(w, a);
    const uint16_t d = sim.nav->dist(F::DIG, i);
    if (d <= 1) {
        // find an adjacent planned cell to work on
        int t = a.target;
        const auto& DIGT = digT();
        if (t < 0 || !(w.flags[t] & Flag::PLAN) || !DIGT[w.mat[t]] || std::abs(t % W - a.x) > 1 || std::abs(t / W - a.y) > 1) {
            t = -1;
            const int start = sim.rand.integer(8);
            for (int kk = 0; kk < 8; kk++) {
                const int k = (kk + start) & 7;
                const int j = i + NAV_DY[k] * W + NAV_DX[k];
                if (j < 0 || j >= w.N) continue;
                if ((w.flags[j] & Flag::PLAN) && DIGT[w.mat[j]]) { t = j; break; }
            }
            a.target = t; a.digT = 0;
        }
        if (t >= 0) {
            const uint8_t m = w.mat[t];
            const int mo = w.moist[t];
            const double wetF = MP.moistHold[m] ? (mo > 40 && mo < 200 ? 0.7 : mo >= 225 ? 1.3 : 1) : 1;
            const double need = MP.dig[m] * wetF / sim.species->dig / (a.caste == Caste::Queen ? 0.6 : a.caste == Caste::Soldier ? 1.3 : 1);
            a.digT += 1;
            // face the work
            a.hx = t % W - a.x; a.hy = t / W - a.y;
            a.dir = headingDir(a.hy, a.hx);
            if ((a.digT & 7) == 0) a.frame ^= 1;
            if (a.digT >= need) excavate(a, t, sim);
            return;
        }
    }
    const R r = goField(a, F::DIG, sim);
    if (r == R::Moved) a.timer = 0;
    else if (r == R::Unreach && a.caste != Caste::Queen) { a.timer++; if (a.timer > 300) { a.task = Task::Rest; a.timer = 0; } }
}

// on the surface, or standing in the mouth of an entrance
bool nearOutside(const Ant& a, const Sim& sim, int d) {
    const World& w = *sim.world;
    const int i = idx(w, a);
    return w.bg[i] == 0 || sim.nav->dist(F::OUT, i) <= d;
}

int scanFood(const Ant& a, const World& w, int r) {
    const int W = w.W;
    int best = -1, bd = 1000000000;
    for (int dy = -r; dy <= r; dy++) {
        const int y = a.y + dy;
        if (y < 0 || y >= w.H) continue;
        for (int dx = -r; dx <= r; dx++) {
            const int x = a.x + dx;
            if (x < 0 || x >= W) continue;
            const int i = y * W + x;
            if (w.mat[i] == M::FOOD && w.bg[i] == 0 && i != a.badT &&
                (navWalkable(w, i - 1) || navWalkable(w, i + 1) || navWalkable(w, i - W) || navWalkable(w, i - W - 1) || navWalkable(w, i - W + 1))) {
                const int dd = dx * dx + dy * dy;
                if (dd < bd) { bd = dd; best = i; }
            }
        }
    }
    return best;
}

// a worm (or other small live prey) within sight on the surface
const Creature* huntTarget(const Ant& a, Sim& sim) {
    if (!sim.creatures || sim.creatures->list.empty()) return nullptr;
    const Creature* best = nullptr;
    double bd = 12;
    for (const Creature& c : sim.creatures->list) {
        if (!c.alive || c.type != CreatureType::Worm) continue;
        const double d = std::fabs(c.x - a.x) + std::fabs(c.y - a.y);
        if (d < bd) { bd = d; best = &c; }
    }
    return best;
}

void stepToward(Ant& a, int tx, int ty, const World& w, Rng& rng) {
    const int W = w.W, i = idx(w, a);
    int pick = -1;
    double bestS = js::hypot(tx - a.x, ty - a.y) + 0.5;
    for (int k = 0; k < 8; k++) {
        const int nx = a.x + NAV_DX[k], ny = a.y + NAV_DY[k];
        if (!w.inb(nx, ny)) continue;
        const int j = i + NAV_DY[k] * W + NAV_DX[k];
        if (!navWalkable(w, j)) continue;
        const double s = js::hypot(tx - nx, ty - ny) + rng.next() * 0.3;
        if (s < bestS) { bestS = s; pick = j; }
    }
    if (pick >= 0) { moveTo(a, pick, W); a.stuck = 0; }
    else { a.stuck++; wander(a, w, rng); }
}

bool followTrail(Ant& a, const World& w, Rng& rng, int ex) {
    const int W = w.W, i = idx(w, a);
    const double here = w.pher[i];
    int pick = -1;
    double best = std::max(0.04, here * 0.9);
    // outbound ants only follow the trail away from home (never back toward the nest),
    // so a gap in the trail can't trap them in a back-and-forth loop
    const int away = a.trailDir ? a.trailDir : (a.x >= ex ? 1 : -1);
    for (int k = 0; k < 8; k++) {
        if (NAV_DX[k] == -away) continue;
        const int nx = a.x + NAV_DX[k], ny = a.y + NAV_DY[k];
        if (!w.inb(nx, ny)) continue;
        const int j = i + NAV_DY[k] * W + NAV_DX[k];
        if (!navWalkable(w, j)) continue;
        const double v = double(w.pher[j]) * (NAV_DX[k] == away ? 1.05 : 1) + rng.next() * 0.01;
        if (v > best) { best = v; pick = j; }
    }
    if (pick >= 0) { a.trailDir = away; a.wdir = away; moveTo(a, pick, W); return true; }
    return false;
}

void pickFood(Ant& a, int j, Colony& col, Sim& sim) {
    World& w = *sim.world;
    const int W = w.W;
    const int x = j % W, y = j / W;
    a.carry = Carry::FOOD;
    a.carrySub = w.sub[j];
    w.set(j, M::AIR, 0);
    a.target = -1;
    a.trail = 1;
    // more food nearby? remember it and recruit nest-mates
    int more = 0;
    for (int dy = -5; dy <= 5; dy++)
        for (int dx = -5; dx <= 5; dx++)
            if (w.inb(x + dx, y + dy) && w.mat[(y + dy) * W + x + dx] == M::FOOD) more++;
    if (more > 0) {
        a.memX = x; a.memY = y;
        const bool fresh = std::none_of(col.foodSpots.begin(), col.foodSpots.end(), [x](const FoodSpot& f) { return std::fabs(f.x - x) < 8; });
        col.addSpot(x, y);
        if (more > 6) col.addSpot(x, y);
        if (fresh && more >= 8) {
            const std::string who = a.task == Task::Scout ? "A scout" : "A forager";
            StoryOpts o;
            o.kind = StoryKind::Good; o.icon = "food"; o.x = x; o.y = y; o.label = "food!";
            storyEvent(sim, who + " found a food bonanza (" + std::to_string(more + 1) + " pieces) and is recruiting nest-mates!", o);
        }
    } else {
        a.memX = -1;
    }
}

void forage(Ant& a, Colony& col, Sim& sim, bool scout) {
    if (a.carry) { handleCarry(a, col, sim); return; }
    const World& w = *sim.world;
    const int W = w.W;
    Rng& rng = sim.rand;
    if (!outside(a, w) && !(a.outT > 0 && nearOutside(a, sim, 5))) {
        a.outT = 0;
        a.trailDir = 0;
        if (!col.canForage) { rest(a, col, sim); return; }
        if (a.memX < 0 && !scout && !col.foodSpots.empty() && rng.chance(0.5)) {
            const FoodSpot& s = col.foodSpots[size_t(rng.integer(int(col.foodSpots.size())))];
            a.memX = int(s.x); a.memY = int(s.y);
        }
        goField(a, F::OUT, sim);
        return;
    }
    a.outT++;
    const double maxOut = DAY_TICKS * (scout ? 0.35 : 0.22);
    if (!col.canForage || a.outT > maxOut) {
        const R r = goField(a, F::NEST, sim);
        if (r == R::Unreach) { if (const Entrance* e = nearestEntrance(a, sim)) travelX(a, e->x, sim); }
        return;
    }
    // chasing a seen food item
    if (a.target >= 0) {
        if (w.mat[a.target] != M::FOOD) {
            a.target = -1;
        } else {
            const int tx = a.target % W, ty = a.target / W;
            if (std::abs(tx - a.x) <= 1 && std::abs(ty - a.y) <= 1) { pickFood(a, a.target, col, sim); return; }
            if (!a.canStep) return;
            // step toward it
            stepToward(a, tx, ty, w, rng);
            const double dd = js::hypot(tx - a.x, ty - a.y);
            if (dd < a.tBest - 0.5) { a.tBest = dd; a.tSteps = 0; }
            else a.tSteps++;
            if (a.stuck > 25 || a.tSteps > 30) { a.badT = a.target; a.target = -1; a.stuck = 0; }
            return;
        }
    }
    if (a.canStep && ((sim.time.tick + a.id) & 3) == 0) {
        const int f = scanFood(a, w, scout ? 7 : 6);
        if (f >= 0) { a.target = f; a.tBest = 1e9; a.tSteps = 0; return; }
    }
    // live prey: earthworms on the surface get swarmed and killed
    if (const Creature* prey = huntTarget(a, sim)) {
        if (std::fabs(prey->x - a.x) + std::fabs(prey->y - a.y) <= 2) {
            // biting (damage is applied by the prey's own update); face it and wiggle
            const int s = jsSign(prey->x - a.x);
            if (s) a.hx = s;
            a.dir = a.hx > 0 ? 0 : 8;
            if ((sim.time.tick & 3) == 0) a.frame ^= 1;
            return;
        }
        if (a.canStep) stepToward(a, int(js::round(prey->x)), int(js::round(prey->y)), w, rng);
        return;
    }
    if (!a.canStep) return;
    const Entrance* e = nearestEntrance(a, sim);
    const int ex = e ? e->x : a.x;
    if (!scout && a.memX >= 0) {
        travelX(a, a.memX, sim);
        if (std::abs(a.x - a.memX) <= 2 || a.stuck > 40) { a.memX = -1; a.stuck = 0; }
        return;
    }
    if (!scout && followTrail(a, w, rng, ex)) return;
    // explore with persistence, within the colony's range
    const double range = scout ? W * 0.45 : 60 + std::min(260.0, col.population() * 0.35);
    if (std::abs(a.x - ex) > range) a.wdir = a.x > ex ? -1 : 1;
    else if (rng.chance(0.012)) a.wdir = -a.wdir;
    if (a.x <= 4) a.wdir = 1;
    else if (a.x >= W - 5) a.wdir = -1;
    const R r = goField(a, a.wdir < 0 ? F::EDGE_L : F::EDGE_R, sim);
    if (r == R::Arrived || r == R::Unreach || a.stuck > 20) { a.wdir = -a.wdir; a.stuck = 0; }
}

// Walk to a field's goal, then mostly stay put (with the odd stretch and antenna twitch).
R settle(Ant& a, int f, Sim& sim, double stroll) {
    const uint16_t d = sim.nav->dist(f, idx(*sim.world, a));
    if (d <= 2) {
        a.idleT++;
        if (a.canStep && sim.rand.chance(stroll)) wanderInChamber(a, sim);
        else if (a.idleT % 40 == 0) a.frame ^= 1;
        return R::Arrived;
    }
    a.idleT = 0;
    return goField(a, f, sim);
}

void nurse(Ant& a, Colony& col, Sim& sim) {
    World& w = *sim.world;
    const int W = w.W;
    if (a.carry == Carry::FOOD && a.state == AntState::Feed) {
        // one item is chewed up and shared between several larvae
        const R r = goField(a, F::BROOD, sim);
        const uint16_t d = sim.nav->dist(F::BROOD, idx(w, a));
        if (r == R::Arrived || d <= 3 || (r == R::Unreach && a.stuck > 30)) {
            a.digT++;
            if (a.digT < 12) return;   // a short pause per feeding
            a.digT = 0;
            Brood* best = nullptr;
            int bd = 1000000000;
            for (auto& bp : col.brood) {
                Brood& b = *bp;
                if (!b.alive || b.carried || b.stage != Stage::LARVA || !b.hungry) continue;
                const int dd = std::abs(b.x - a.x) + std::abs(b.y - a.y);
                if (dd < bd) { bd = dd; best = &b; }
            }
            if (best && bd < 40) { best->meals++; best->hungry = false; a.portions--; }
            else { col.foodDebt = std::max(0.0, col.foodDebt - a.portions); a.portions = 0; }   // the rest goes to the queen / nest-mates
            if (a.portions <= 0) { a.carry = Carry::NONE; a.state = AntState::None; }
        }
        return;
    }
    if (a.carry) { handleCarry(a, col, sim); return; }
    // 1. move misplaced brood
    if (!col.pickupWork.empty() && (a.id % 3 == 0 || col.hungryLarvae == 0)) {
        const R r = goField(a, F::PICKUP, sim);
        if (r == R::Arrived) {
            Brood* b = col.broodNear(a.x, a.y, 2);
            if (b && b->misplaced) { col.pickBrood(*b, a); return; }
        }
        if (r != R::Unreach) return;
    }
    // 2. feed hungry larvae
    if (col.hungryLarvae > 0 && !col.foodCells.empty()) {
        // walk to an actual stored food item (the GRAIN field leads right next to one)
        const R r = goField(a, F::GRAIN, sim);
        if (r == R::Arrived) {
            for (int k = 0; k < 8; k++) {
                const int j = idx(w, a) + NAV_DY[k] * W + NAV_DX[k];
                if (w.mat[j] == M::FOOD && sim.nest->chamberMap[j]) {
                    a.carry = Carry::FOOD; a.carrySub = w.sub[j]; a.state = AntState::Feed;
                    const double v = w.sub[j] < FoodT::COUNT && FOOD_VALUE[w.sub[j]] ? FOOD_VALUE[w.sub[j]] : 2;
                    a.portions = std::max(2, int(js::round(v * 1.5)));
                    w.set(j, M::AIR, 0);
                    return;
                }
            }
        }
        if (r != R::Unreach) return;
    }
    // 3. tend the brood pile: settle beside it and groom, don't pace about
    settle(a, F::BROOD, sim, 0.02);
}

void midden(Ant& a, Colony& col, Sim& sim) {
    if (a.carry) { handleCarry(a, col, sim); return; }
    World& w = *sim.world;
    const int W = w.W;
    const R r = goField(a, F::TRASH, sim);
    if (r == R::Arrived) {
        for (int dy = -1; dy <= 1; dy++) {
            for (int dx = -1; dx <= 1; dx++) {
                const int x = a.x + dx, y = a.y + dy;
                if (!w.inb(x, y)) continue;
                const int i = y * W + x;
                const uint8_t m = w.mat[i];
                if (m == M::CORPSE || m == M::WASTE) {
                    const Chamber* ch = sim.nest->chamberAt(x, y);
                    if (ch && ch->type == ChamberType::Midden) continue;
                    a.carry = Carry::TRASH; a.carryMat = m; a.carrySub = w.sub[i];
                    w.set(i, M::AIR, 0);
                    return;
                }
                if (m == M::FOOD && w.bg[i] == 1 && !sim.nest->chamberMap[i]) {
                    a.carry = Carry::FOOD; a.carrySub = w.sub[i];
                    w.set(i, M::AIR, 0);
                    return;
                }
            }
        }
        if (a.canStep) wander(a, w, sim.rand);
    } else if (r == R::Unreach) {
        a.timer++;
        if (a.timer > 200) { a.task = Task::Rest; a.timer = 0; }
    }
}

void defend(Ant& a, Colony& col, Sim& sim) {
    if (a.carry) { handleCarry(a, col, sim); return; }
    if (Creature* c = sim.creatures ? sim.creatures->nearest(a.x, a.y, 3) : nullptr) {
        const double dmg = (a.caste == Caste::Soldier ? 0.11 : 0.03) * sim.species->strength * (0.6 + sim.species->aggression * 0.6);
        c->hp -= dmg;
        c->antDmg += dmg;
        const int s = jsSign(c->x - a.x);
        if (s) a.hx = s;
        a.hy = 0;
        a.dir = a.hx > 0 ? 0 : 8;
        if ((sim.time.tick & 3) == 0) a.frame ^= 1;
        return;
    }
    const R r = goField(a, F::THREAT, sim);
    if (r == R::Unreach) { a.timer++; if (a.timer > 120) { a.task = Task::Rest; a.timer = 0; } }
}

void rest(Ant& a, Colony& col, Sim& sim) {
    if (a.carry) { handleCarry(a, col, sim); return; }
    settle(a, F::NEST, sim, 0.01);
}

void queenTask(Ant& a, Colony& col, Sim& sim) {
    if (a.carry) { handleCarry(a, col, sim); return; }
    const World& w = *sim.world;
    const auto qs = sim.nest->ofType(ChamberType::Queen);
    const Chamber* qc = qs.empty() ? nullptr : qs[0];
    const Chamber* here = sim.nest->chamberAt(a.x, a.y);
    if (qc && here != qc && std::any_of(qc->cells.begin(), qc->cells.end(), [&](int i) { return navWalkable(w, i); })) {
        // walk back to the royal chamber (uses the nest field as a rough guide)
        goField(a, F::NEST, sim);
        return;
    }
    a.idleT++;
    if (a.canStep && sim.rand.chance(0.006)) wanderInChamber(a, sim);
    else if (a.idleT % 60 == 0) a.frame ^= 1;
}

void flight(Ant& a, Sim& sim) {
    const World& w = *sim.world;
    if (a.state == AntState::Fly) return;
    if (!outside(a, w)) { goField(a, F::OUT, sim); return; }
    // climb a little then take off
    a.timer++;
    if (a.timer > 40) { a.state = AntState::Fly; a.fx = a.x; a.fy = a.y; }
    else if (a.canStep) wander(a, w, sim.rand);
}

void fly(Ant& a, Colony& col, Sim& sim) {
    const double wind = sim.weather->wind * sim.weather->windDir;
    a.fy -= 0.35 + sim.rand.next() * 0.25;
    a.fx += wind * 0.5 + std::sin((sim.time.tick + a.id * 13) * 0.15) * 0.5;
    a.x = int(js::round(a.fx)); a.y = int(js::round(a.fy));
    a.hx = 1; a.hy = -1; a.frame ^= 1;
    a.dir = wind >= 0 ? 14 : 10;
    if (a.fy < 1 || a.fx < 0 || a.fx >= sim.world->W) {
        a.x = int(js::clamp(a.x, 0, sim.world->W - 1)); a.y = std::max(0, a.y);
        col.stats.alatesFlown++;
        col.kill(a, "flew away");
    }
}

} // namespace

void antUpdate(Ant& a, Colony& col, Sim& sim) {
    World& w = *sim.world;
    const int W = w.W;
    const auto& mat = w.mat;
    const double dtDay = 1.0 / DAY_TICKS;
    a.age += dtDay;
    if (a.callow > 0) a.callow -= dtDay;
    if (a.age > a.life) { col.kill(a, "old age"); return; }
    if (a.task == Task::Flight && a.state == AntState::Fly) { fly(a, col, sim); return; }

    const int i = a.y * W + a.x;
    const uint8_t m = mat[i];
    const int64_t t = sim.time.tick;
    // --- water ---
    if (m == M::WATER) {
        const bool raft = sim.species->rafting || col.has(Up::Rafting);
        a.drown += raft ? 0.33 : 1;
        if (a.drown > DROWN * (a.caste == Caste::Queen ? 2 : 1)) { col.kill(a, "drowned"); return; }
        if ((t + a.id) % 4 == 0) swim(a, w, sim.rand);
        return;
    } else if (a.drown > 0) {
        a.drown = std::max(0.0, a.drown - 0.5);
    }
    // --- buried by sand or a cave-in ---
    if (MP.solid[m]) {
        if (!escape(a, w, sim.rand)) {
            a.buried++;
            if (a.buried > 700) col.kill(a, "crushed in a cave-in");
            return;
        }
    } else if (a.buried > 0) {
        a.buried = 0;
    }
    // --- gravity ---
    if (!navWalkable(w, i) && a.y < w.H - 1) {
        const int b = i + W;
        if (mat[b] == M::AIR || mat[b] == M::WATER) { a.y++; return; }
    }
    // --- sealed in a pocket (e.g. inside a spoil mound or behind a cave-in)? dig out ---
    if ((t + a.id) % 30 == 0 && a.caste != Caste::Queen) {
        const Nav& nav = *sim.nav;
        if (nav.srcCount[F::NEST] > 0 && nav.srcCount[F::OUT] > 0 && nav.dist(F::NEST, i) >= NAV_UNREACH && nav.dist(F::OUT, i) >= NAV_UNREACH) {
            a.lost += 30;
            if (a.lost > 600) { digOut(a, sim); a.lost = 450; }
        } else {
            a.lost = 0;
        }
    }
    // --- weather exposure on the surface ---
    if (w.bg[i] == 0 && (t + a.id) % 60 == 0) {
        const double T = sim.weather->temp;
        if (T < 0 || T > 46) {
            a.hp -= (T < 0 ? -T * 0.05 + 0.1 : (T - 46) * 0.1 + 0.1) * (1.2 - sim.species->coldTol * 0.5);
            if (a.hp <= 0) { col.kill(a, T < 0 ? "froze" : "heatstroke"); return; }
        }
    }
    if (a.hp < a.maxHp && ((t + a.id) & 127) == 0) a.hp = std::min(a.maxHp, a.hp + 0.05);

    double spd = a.speed * (a.carry ? 0.8 : 1);
    if ((a.task == Task::Forage || a.task == Task::Scout) && col.has(Up::Trails)) spd *= 1.15;
    a.moveAcc += spd;
    a.canStep = a.moveAcc >= 1;
    if (a.canStep) a.moveAcc -= 1;

    switch (a.task) {
        case Task::Dig: dig(a, col, sim); break;
        case Task::Forage: forage(a, col, sim, false); break;
        case Task::Scout: forage(a, col, sim, true); break;
        case Task::Nurse: nurse(a, col, sim); break;
        case Task::Trash: midden(a, col, sim); break;
        case Task::Defend: defend(a, col, sim); break;
        case Task::Queen: queenTask(a, col, sim); break;
        case Task::Flight: flight(a, sim); break;
        default: rest(a, col, sim); break;
    }
}

} // namespace ant
