#include "sim/Nest.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "core/JsMath.h"
#include "core/Rng.h"
#include "sim/Colony.h"
#include "sim/Materials.h"
#include "sim/Nav.h"
#include "sim/Physics.h"
#include "sim/Plants.h"
#include "sim/Sim.h"
#include "sim/Story.h"
#include "sim/Time.h"
#include "sim/World.h"

namespace ant {

namespace {

constexpr double PI = std::numbers::pi;

const ChamberTypeInfo CHAMBER_TYPES[] = {
    {"queen", "Royal chamber", "#e3c26b"},
    {"brood", "Nursery", "#f1e9d4"},
    {"food", "Granary", "#d9a93f"},
    {"midden", "Midden", "#8a8f6a"},
    {"rest", "Gallery", "#b59a7a"},
};

bool diggable(uint8_t m) { return MP.dig[m] > 0; }
bool blocksPlan(uint8_t m) { return m == M::ROCK || m == M::BEDROCK || m == M::ROOT; }

double angDiff(double a, double b) {
    double d = a - b;
    while (d > PI) d -= PI * 2;
    while (d < -PI) d += PI * 2;
    return d;
}

} // namespace

const ChamberTypeInfo& chamberInfo(ChamberType t) { return CHAMBER_TYPES[size_t(t)]; }

std::optional<ChamberType> chamberTypeFromKey(const std::string& key) {
    for (size_t i = 0; i < size_t(ChamberType::Count); i++)
        if (key == CHAMBER_TYPES[i].key) return ChamberType(i);
    return std::nullopt;
}

Nest::Nest(Sim& s) : sim(s), world(*s.world) {
    chamberMap.init(world.W, world.H, 0);
    workSeen_.assign(size_t(world.N), 0);
}

bool Nest::deepUpgrade() const { return sim.colonyHas("deep"); }

// ---- Basic queries -------------------------------------------------------------------------

Chamber* Nest::chamberAt(int x, int y) {
    if (!world.inb(x, y)) return nullptr;
    const int id = chamberMap[ptrdiff_t(y) * world.W + x];
    return id ? byId(id) : nullptr;
}

Chamber* Nest::byId(int id) {
    for (auto& c : chambers) if (c->id == id) return c.get();
    return nullptr;
}

std::vector<Chamber*> Nest::ofType(ChamberType t) {
    std::vector<Chamber*> out;
    for (auto& c : chambers) if (c->type == t) out.push_back(c.get());
    return out;
}

double Nest::depthAt(double x, double y) const {
    return y - world.surf[size_t(js::clamp(js::toInt32(x), 0, world.W - 1))];
}

// ---- Founding: choose a spot and lay out the first plan --------------------------------------

void Nest::foundColony(Rng& rng) {
    const int W = world.W;
    int best = 0;
    double bestScore = -1e9;
    for (int k = 0; k < 40; k++) {
        const int x = rng.irange(int(js::round(W * 0.2)), int(js::round(W * 0.8)));
        const int s = world.surf[size_t(x)];
        double score = -s * 0.8;                                  // prefer higher ground
        score -= std::abs(world.surf[size_t(x - 6)] - world.surf[size_t(x + 6)]) * 2;
        for (int y = s; y < s + 60; y += 2)
            for (int dx = -6; dx <= 6; dx += 3)
                if (blocksPlan(world.mat[ptrdiff_t(y) * W + x + dx])) score -= 6;
        // keep clear of boulders sitting on the surface (ants need room to dump soil)
        for (int dx = -18; dx <= 18; dx += 2)
            for (int y = s - 14; y <= s + 2; y += 2)
                if (world.mat[ptrdiff_t(y) * W + x + dx] == M::ROCK) score -= 3;
        for (const Plant& p : sim.plants->list) {
            const bool big = p.kind == PlantKind::Tree || p.kind == PlantKind::Pine || p.kind == PlantKind::Palm ||
                             p.kind == PlantKind::Olive || p.kind == PlantKind::Acacia;
            if (big && std::abs(p.x - x) < 16) score -= 25;
        }
        score += rng.range(0, 12);
        if (score > bestScore) { bestScore = score; best = x; }
    }
    const int ex = best;
    addEntrance(ex);
    // initial shaft down to the royal chamber
    const double shaftAng = PI / 2 + rng.range(-0.35, 0.35);
    const double shaftLen = rng.range(30, 44);
    const Path shaft = steer(ex, world.surf[size_t(ex)], shaftAng, shaftLen, {0.12, 1.6, 12}, rng);
    commitPath(shaft, 1.6, 4);
    entrances[0].shaft = shaft;
    const Pt end = shaft.back();
    const int dir = rng.sign();
    const double qLen = rng.range(8, 14);
    const Path toQueen = steer(end[0], end[1], dir > 0 ? 0.25 : PI - 0.25, qLen, {0.1, 1.6, 8}, rng);
    commitPath(toQueen, 1.6);
    const Pt qe = toQueen.back();
    Chamber* q = tryChamber(ChamberType::Queen, qe[0] + dir * 8, qe[1] + 1, 9, 5);
    if (!q) q = forceChamber(ChamberType::Queen, qe[0] + dir * 8, qe[1] + 1, 8, 4);
    queenChamberId = q->id;
    // a nursery and a granary off the shaft
    BranchOpt brood;
    brood.from = &shaft; brood.minDepth = 18; brood.maxDepth = 60; brood.dir = -dir;
    autoBranch(ChamberType::Brood, rng, brood);
    BranchOpt food;
    food.from = &shaft; food.minDepth = 10; food.maxDepth = 35;
    autoBranch(ChamberType::Food, rng, food);
    refresh();
}

// dig everything planned instantly (used for an "established" start)
void Nest::excavateAll(const std::function<bool(int)>& filter) {
    for (int i : planned) {
        if (filter && !filter(i)) continue;
        const uint8_t m = world.mat[i];
        if (diggable(m) && MP.solid[m]) { world.mat[i] = M::AIR; world.sub[i] = 0; world.moist[i] = 0; }
    }
    world.version++;
    refresh();
}

Entrance& Nest::addEntrance(int x) {
    Entrance e;
    e.x = x;
    e.y = world.surf[size_t(x)];
    e.id = int(entrances.size());
    entrances.push_back(std::move(e));
    return entrances.back();
}

// ---- Path steering -------------------------------------------------------------------------
// Walk from (x,y) along an angle, wobbling and steering around rocks/roots/chambers.
Path Nest::steer(double x, double y, double ang, double len, const SteerOpt& opt, Rng& rng, const Pt* target) {
    Path pts{{x, y}};
    const double r = opt.r;
    static const double OFFS[] = {0, 0.35, -0.35, 0.7, -0.7, 1.05, -1.05};
    for (int s = 0; s < len; s++) {
        double a = ang + rng.range(-opt.wobble, opt.wobble);
        if (target) {
            const double ta = std::atan2((*target)[1] - y, (*target)[0] - x);
            a = a + angDiff(ta, a) * 0.25;
        }
        bool ok = false;
        for (double off : OFFS) {
            const double aa = a + off;
            const double nx = x + std::cos(aa), ny = y + std::sin(aa);
            if (clearAt(nx, ny, r + 1, int(pts.size()) > opt.free)) { x = nx; y = ny; ang = aa * 0.6 + ang * 0.4; ok = true; break; }
        }
        if (!ok) break;
        pts.push_back({x, y});
        if (target && js::hypot((*target)[0] - x, (*target)[1] - y) < 2) break;
    }
    return pts;
}

// started = we are past the first few cells of the path (so stay buried and avoid chambers)
bool Nest::clearAt(double x, double y, double r, bool started) const {
    const int W = world.W;
    if (x < 6 || x > W - 7 || y > world.H - 10) return false;
    if (y > world.waterTable - sim.physics->seasonalWT - 14) return false;
    if (started && y - world.surf[size_t(js::toInt32(x))] < 5) return false;
    for (double dy = -r; dy <= r; dy++) {
        for (double dx = -r; dx <= r; dx++) {
            const int ix = int(js::round(x + dx)), iy = int(js::round(y + dy));
            if (!world.inb(ix, iy)) return false;
            const ptrdiff_t i = ptrdiff_t(iy) * W + ix;
            if (blocksPlan(world.mat[i])) return false;
            if (started && chamberMap[i]) return false;
        }
    }
    return true;
}

// narrowTop: the first few cells of an entrance shaft stay a small 1-2 cell hole, like a real nest
// entrance (a wide pit would split the surface in two for walking ants)
void Nest::commitPath(const Path& pts, double r, int narrowTop) {
    for (size_t k = 0; k < pts.size(); k++) {
        const int kk = int(k);
        markDisc(pts[k][0], pts[k][1], kk < narrowTop ? 0.75 : kk < narrowTop + 2 ? 1.1 : r);
    }
    for (size_t k = 0; k < pts.size(); k += 3) tunnelPts.push_back(pts[k]);
}

void Nest::markDisc(double cx, double cy, double r) {
    const int W = world.W;
    for (int y = int(std::floor(cy - r)); y <= cy + r; y++) {
        for (int x = int(std::floor(cx - r)); x <= cx + r; x++) {
            if (!world.inb(x, y)) continue;
            if ((x - cx) * (x - cx) + (y - cy) * (y - cy) > r * r + 0.3) continue;
            markCell(y * W + x);
        }
    }
}

void Nest::markCell(int i) {
    if (world.bg[i] == 0 && world.mat[i] == M::AIR) return;   // open sky: nothing to dig
    if (blocksPlan(world.mat[i])) return;
    if (!(world.flags[i] & Flag::PLAN)) { world.flags[i] |= Flag::PLAN; planned.push_back(i); }
}

// Flat-floored, dome-roofed chamber
std::vector<int> Nest::chamberCells(int cx, int cy, int rx, int ry) const {
    std::vector<int> cells;
    const int W = world.W;
    const double floor = cy + ry * 0.55;
    for (int y = int(std::floor(double(cy - ry))); y <= std::ceil(floor); y++) {
        for (int x = cx - rx; x <= cx + rx; x++) {
            const double dx = double(x - cx) / rx, dy = double(y - cy) / ry;
            if (dx * dx + dy * dy <= 1 && y <= floor) cells.push_back(y * W + x);
        }
    }
    return cells;
}

Chamber* Nest::tryChamber(ChamberType type, double cxIn, double cyIn, int rx, int ry, const ChamberOpt& opts) {
    const int W = world.W;
    const int cx = int(js::round(cxIn)), cy = int(js::round(cyIn));
    if (cx - rx < 8 || cx + rx > W - 8 || cy + ry > world.waterTable - sim.physics->seasonalWT - 12) return nullptr;
    if (cy - ry - world.surf[size_t(cx)] < 8 && !opts.shallowOk) return nullptr;
    std::vector<int> cells = chamberCells(cx, cy, rx, ry);
    for (int i : cells) {
        if (!world.inb(i % W, i / W)) return nullptr;
        if (blocksPlan(world.mat[i])) return nullptr;
        if (chamberMap[i]) return nullptr;
        if (world.bg[i] == 0) return nullptr;
    }
    // keep a little soil between chambers
    for (const auto& c : chambers) {
        const double dx = double(c->cx - cx) / (c->rx + rx + 5), dy = double(c->cy - cy) / (c->ry + ry + 5);
        if (dx * dx + dy * dy < 1) return nullptr;
    }
    auto c = std::make_unique<Chamber>();
    c->type = type; c->cx = cx; c->cy = cy; c->rx = rx; c->ry = ry; c->cells = std::move(cells); c->player = opts.player;
    Chamber* raw = c.get();
    raw->id = nextId++;
    raw->floorY = int(std::floor(cy + ry * 0.55));
    raw->cap = int(js::round(raw->cells.size() * 0.55));
    for (int i : raw->cells) { chamberMap[i] = uint16_t(raw->id); world.flags[i] |= Flag::CHAMBER; markCell(i); }
    chambers.push_back(std::move(c));
    return raw;
}

Chamber* Nest::forceChamber(ChamberType type, double cxIn, double cyIn, int rx, int ry, bool player) {
    const int cx = int(js::round(cxIn)), cy = int(js::round(cyIn));
    std::vector<int> cells;
    for (int i : chamberCells(cx, cy, rx, ry))
        if (i >= 0 && i < world.N && !chamberMap[i]) cells.push_back(i);
    auto c = std::make_unique<Chamber>();
    c->type = type; c->cx = cx; c->cy = cy; c->rx = rx; c->ry = ry; c->cells = std::move(cells); c->player = player;
    Chamber* raw = c.get();
    raw->id = nextId++;
    raw->floorY = int(std::floor(cy + ry * 0.55));
    raw->cap = int(js::round(raw->cells.size() * 0.55));
    for (int i : raw->cells) { chamberMap[i] = uint16_t(raw->id); world.flags[i] |= Flag::CHAMBER; markCell(i); }
    chambers.push_back(std::move(c));
    return raw;
}

void Nest::removeChamber(int id) {
    Chamber* c = byId(id);
    if (!c) return;
    for (int i : c->cells)
        if (chamberMap[i] == id) { chamberMap[i] = 0; world.flags[i] &= uint8_t(~Flag::CHAMBER); }
    std::erase_if(chambers, [id](const std::unique_ptr<Chamber>& k) { return k->id == id; });
}

// Branch a tunnel off an existing tunnel and end it in a new chamber.
Chamber* Nest::autoBranch(ChamberType type, Rng& rng, const BranchOpt& opt) {
    static const double SIZE[][2] = {{8, 10}, {8, 13}, {7, 12}, {6, 9}, {8, 14}};   // queen brood food midden rest
    const double* size = SIZE[size_t(type)];
    const Path& pool = opt.from ? *opt.from : tunnelPts;
    for (int attempt = 0; attempt < 24; attempt++) {
        if (pool.empty()) { rng.next(); return nullptr; }   // rng.pick([]) still draws
        const Pt a = rng.pick(pool);
        const double depth = a[1] - world.surf[size_t(js::toInt32(a[0]))];
        if (opt.minDepth && depth < *opt.minDepth) continue;
        if (opt.maxDepth && depth > *opt.maxDepth) continue;
        const int dir = opt.dir ? opt.dir : rng.sign();
        const double slope = rng.range(0.05, 0.6);
        const double ang = dir > 0 ? slope : PI - slope;
        const double len = rng.range(12, 40) * (deepUpgrade() ? 1.3 : 1);
        const Path path = steer(a[0], a[1], ang, len, {0.14, 1.6, 8}, rng);
        if (path.size() < 8) continue;
        const Pt e = path.back();
        const double rx = rng.range(size[0], size[1]);
        const double ry = std::max(3.5, rx * rng.range(0.42, 0.55));
        Chamber* c = tryChamber(type, e[0] + dir * (rx - 2), e[1] + ry * 0.2, int(js::round(rx)), int(js::round(ry)));
        if (!c) continue;
        commitPath(path, 1.6);
        return c;
    }
    return nullptr;
}

bool Nest::deepen(Rng& rng) {
    if (tunnelPts.empty()) return false;
    // start from one of the deepest points
    Path sorted = tunnelPts;
    auto depth = [&](const Pt& p) { return p[1] - world.surf[size_t(js::toInt32(p[0]))]; };
    std::stable_sort(sorted.begin(), sorted.end(), [&](const Pt& a, const Pt& b) { return depth(b) - depth(a) < 0; });
    sorted.resize(std::max<size_t>(1, size_t(std::ceil(sorted.size() * 0.15))));
    const Pt a = rng.pick(sorted);
    const double ang = PI / 2 + rng.range(-0.6, 0.6);
    const double len = rng.range(22, 48);
    const Path path = steer(a[0], a[1], ang, len, {0.18, 1.6, 8}, rng);
    if (path.size() < 10) return false;
    commitPath(path, 1.6);
    return true;
}

bool Nest::newEntrance(Rng& rng) {
    const int W = world.W;
    for (int attempt = 0; attempt < 12; attempt++) {
        const Entrance& base = rng.pick(entrances);
        const int sgn = rng.sign();
        const int x = int(js::round(base.x + sgn * rng.range(45, 150)));
        if (x < 30 || x > W - 30) continue;
        if (std::any_of(entrances.begin(), entrances.end(), [x](const Entrance& e) { return std::abs(e.x - x) < 30; })) continue;
        // connect to the nearest tunnel point
        const Pt* best = nullptr;
        double bd = 1e9;
        for (const Pt& p : tunnelPts) {
            const double d = js::hypot(p[0] - x, p[1] - world.surf[size_t(x)]);
            if (d < bd && p[1] - world.surf[size_t(js::toInt32(p[0]))] > 12) { bd = d; best = &p; }
        }
        if (!best || bd > 220) continue;
        const Pt target = *best;
        const double ang = std::atan2(target[1] - world.surf[size_t(x)], target[0] - x);
        const Path path = steer(x, world.surf[size_t(x)], (ang + PI / 2) / 2, bd * 1.6, {0.12, 1.6, 14}, rng, &target);
        const Pt end = path.back();
        if (js::hypot(end[0] - target[0], end[1] - target[1]) > 3) continue;
        commitPath(path, 1.6, 4);
        Entrance& e = addEntrance(x);
        e.shaft = path;
        StoryOpts so;
        so.icon = "door"; so.x = x; so.y = world.surf[size_t(x)] - 1;
        storyEvent(sim, "The colony is opening a new entrance.", so);
        return true;
    }
    return false;
}

// ---- Periodic upkeep -----------------------------------------------------------------------

void Nest::update() {
    refresh();
    const int64_t hour = int64_t(std::floor(sim.time.tick / HOUR_TICKS));
    if (autoPlan && sim.colony && hour != lastExpand && hour % 2 == 0) {
        lastExpand = hour;
        autoExpand();
    }
}

void Nest::autoExpand() {
    Colony* col = sim.colony.get();
    Rng& rng = sim.rand;
    if (!col || col->dead) return;
    if (pct < 0.82 && frontier.size() > 12) return;
    const int pop = col->population();
    auto nType = [&](ChamberType t) { return int(ofType(t).size()); };
    using CT = ChamberType;
    std::vector<std::pair<CT, int>> needs;
    const size_t broodN = col->brood.size();
    if (ofType(CT::Queen).empty()) needs.push_back({CT::Queen, 10});
    if (nType(CT::Brood) < std::max(1.0, std::ceil((broodN + 12) / 45.0))) needs.push_back({CT::Brood, 5});
    const auto foods = ofType(CT::Food);
    const bool foodFull = foods.empty() || std::all_of(foods.begin(), foods.end(), [](const Chamber* c) { return c->food > c->cap * 0.6; });
    if (foodFull) needs.push_back({CT::Food, 4});
    if (pop > 25 && nType(CT::Midden) < 1 + pop / 500) needs.push_back({CT::Midden, 3});
    if (nType(CT::Rest) < pop / 90) needs.push_back({CT::Rest, 2});
    std::stable_sort(needs.begin(), needs.end(), [](const auto& a, const auto& b) { return b.second < a.second; });
    bool did = false;
    static const int DEPTH[][2] = {{30, 160}, {20, 170}, {10, 110}, {15, 200}, {15, 260}};   // queen brood food midden rest
    for (const auto& [t, prio] : needs) {
        const int* depthR = DEPTH[size_t(t)];
        const double deep = col->has(Up::Deep) ? 1.6 : 1;
        BranchOpt o;
        o.minDepth = depthR[0];
        o.maxDepth = depthR[1] * deep;
        if (autoBranch(t, rng, o)) { did = true; break; }
    }
    if (!did && (!needs.empty() || pct > 0.95)) {
        const double maxDepthAllowed = 140 + pop * 0.25 * (col->has(Up::Deep) ? 1.8 : 1);
        if (maxDepth < maxDepthAllowed && rng.chance(0.6)) did = deepen(rng);
    }
    const size_t entrCap = col->has(Up::Deep) ? 6 : 4;
    if (pop > 130.0 * entrances.size() && entrances.size() < entrCap && rng.chance(0.5)) newEntrance(rng);
}

void Nest::refresh() {
    const int W = world.W;
    const int N = world.N;
    const auto& mat = world.mat;
    const auto& flags = world.flags;
    frontier.clear();
    workCells.clear();
    int total = 0, dugN = 0, maxD = 0;
    std::vector<int> keep;
    keep.reserve(planned.size());
    const int NBo[8] = {-W - 1, -W, -W + 1, -1, 1, W - 1, W, W + 1};
    for (int i : planned) {
        if (!(flags[i] & Flag::PLAN)) continue;
        keep.push_back(i);
        const uint8_t m = mat[i];
        if (blocksPlan(m)) continue;
        total++;
        // stored food / refuse lying in the nest is not soil to dig (cleaners deal with strays)
        const bool stored = m == M::FOOD || m == M::CORPSE || m == M::WASTE;
        if (m == M::AIR || m == M::WATER || stored) {
            dugN++;
            const int d = i / W - world.surf[size_t(i % W)];
            if (d > maxD) maxD = d;
            continue;
        }
        if (!diggable(m)) continue;
        // frontier: touches open air
        bool touches = false;
        for (int k = 0; k < 8; k++) {
            const int j = i + NBo[k];
            if (j < 0 || j >= N) continue;
            if (mat[j] == M::AIR) {
                touches = true;
                if (navWalkable(world, j) && !workSeen_[size_t(j)]) { workSeen_[size_t(j)] = 1; workCells.push_back(j); }
            }
        }
        if (touches) frontier.push_back(i);
    }
    for (int j : workCells) workSeen_[size_t(j)] = 0;
    planned = std::move(keep);
    totalPlan = total;
    dug = dugN;
    pct = total ? double(dugN) / total : 1;
    maxDepth = maxD;
    // chamber food fill
    for (auto& c : chambers) {
        if (c->type != ChamberType::Food) continue;
        int f = 0;
        for (int i : c->cells) if (mat[i] == M::FOOD) f++;
        c->food = f;
    }
}

// ---- Player designations -------------------------------------------------------------------

void Nest::designate(double cx, double cy, double r, bool on) {
    const int W = world.W;
    for (int y = int(std::floor(cy - r)); y <= cy + r; y++) {
        for (int x = int(std::floor(cx - r)); x <= cx + r; x++) {
            if (!world.inb(x, y) || (x - cx) * (x - cx) + (y - cy) * (y - cy) > r * r + 0.3) continue;
            const int i = y * W + x;
            if (on) { markCell(i); continue; }
            Chamber* c = chamberMap[i] ? chamberAt(x, y) : nullptr;
            if (c) {
                if (c->type == ChamberType::Queen && ofType(ChamberType::Queen).size() < 2) continue;   // never erase the only royal chamber
                for (int k : c->cells) world.flags[k] &= uint8_t(~Flag::PLAN);
                removeChamber(c->id);
            } else {
                world.flags[i] &= uint8_t(~Flag::PLAN);
            }
        }
    }
    const int ix = js::toInt32(cx), iy = js::toInt32(cy);
    if (on && world.inb(ix, iy) && world.bg[ptrdiff_t(iy) * W + ix]) tunnelPts.push_back({cx, cy});
}

// ---- Storm plugging ------------------------------------------------------------------------

void Nest::plugEntrances() {
    if (plugged) return;
    const int W = world.W;
    plugged = true;
    for (Entrance& e : entrances) {
        e.plug.clear();
        for (int dy = 0; dy < 4; dy++) {
            for (int dx = -1; dx <= 1; dx++) {
                const int x = e.x + dx, y = world.surf[size_t(e.x)] + dy;
                if (!world.inb(x, y)) continue;
                const int i = y * W + x;
                if (world.mat[i] == M::AIR && world.bg[i] == 1) {
                    world.set(i, M::LOOSE, M::TOPSOIL);
                    world.flags[i] |= Flag::PLUG;
                    world.flags[i] &= uint8_t(~Flag::PLAN);
                    e.plug.push_back(i);
                }
            }
        }
    }
}

void Nest::unplugEntrances() {
    if (!plugged) return;
    plugged = false;
    for (Entrance& e : entrances) {
        for (int i : e.plug) {
            world.flags[i] |= Flag::PLAN;
            world.flags[i] &= uint8_t(~Flag::PLUG);
            if (std::find(planned.begin(), planned.end(), i) == planned.end()) planned.push_back(i);
        }
        e.plug.clear();
    }
}

} // namespace ant
