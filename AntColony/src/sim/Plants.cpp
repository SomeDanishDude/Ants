#include "sim/Plants.h"

#include <algorithm>
#include <cmath>

#include "core/JsMath.h"
#include "core/Rng.h"
#include "sim/Data.h"
#include "sim/Materials.h"
#include "sim/World.h"

namespace ant {

static const char* KIND_NAMES[] = {"grass", "tallgrass", "flower", "bush", "tree", "pine", "acacia", "olive", "palm", "succulent", "cactus", "fern"};
static constexpr double PI = 3.141592653589793;

const char* plantKindName(PlantKind k) { return KIND_NAMES[size_t(k)]; }
PlantKind plantKindFromName(const std::string& s, bool* ok) {
    for (size_t i = 0; i < size_t(PlantKind::Count); i++) if (s == KIND_NAMES[i]) { if (ok) *ok = true; return PlantKind(i); }
    if (ok) *ok = false;
    return PlantKind::Grass;
}

Plants::Plants(World& w) : world(w), flora(size_t(w.W) * w.H, 0) {}

bool Plants::nearSurfaceRock(int x, int r) const {
    for (double sx : world.surfaceRocks) if (std::fabs(sx - x) < r + 10) return true;
    return false;
}

void Plants::generate(Rng& rng, const Biome& b) {
    const int W = world.W;
    mildWinter = !b.climate.snow;
    biome = &b;
    std::vector<uint8_t> occupied(size_t(W), 0);
    auto freeAt = [&](int x, int r) {
        for (int k = std::max(0, x - r); k <= std::min(W - 1, x + r); k++) if (occupied[size_t(k)]) return false;
        return true;
    };
    auto mark = [&](int x, int r) { for (int k = std::max(0, x - r); k <= std::min(W - 1, x + r); k++) occupied[size_t(k)] = 1; };

    const int nTrees = rng.irange(b.trees[0], b.trees[1]);
    for (int n = 0; n < nTrees; n++) {
        for (int tries = 0; tries < 30; tries++) {
            const int x = rng.irange(40, W - 40);
            if (!freeAt(x, 30) || nearSurfaceRock(x, 8)) continue;
            const std::string kind = rng.pick(b.treeKinds);
            add(rng, kind, x);
            mark(x, 26);
            break;
        }
    }
    auto per100 = [&](double v) { return js::round(v * W / 100); };
    for (int n = 0; n < per100(b.plants.bush); n++) {
        const int x = rng.irange(10, W - 10);
        if (!freeAt(x, 5)) continue;
        add(rng, "bush", x); mark(x, 6);
    }
    for (int n = 0; n < per100(b.plants.cactus); n++) { const int x = rng.irange(10, W - 10); if (freeAt(x, 3)) { add(rng, "cactus", x); mark(x, 3); } }
    for (int n = 0; n < per100(b.plants.succulent); n++) { const int x = rng.irange(10, W - 10); if (freeAt(x, 2)) { add(rng, "succulent", x); mark(x, 2); } }
    for (int n = 0; n < per100(b.plants.fern); n++) { const int x = rng.irange(5, W - 5); if (freeAt(x, 1)) add(rng, "fern", x); }
    for (int n = 0; n < per100(b.plants.flower); n++) {
        const int x = rng.irange(3, W - 3);
        const std::string fl = rng.pick(b.flowers);
        add(rng, "flower", x, fl);
    }
    for (int n = 0; n < per100(b.plants.tallgrass); n++) { const int x = rng.irange(3, W - 3); add(rng, "tallgrass", x); }
    for (int n = 0; n < per100(b.plants.grass); n++) { const int x = rng.irange(2, W - 2); add(rng, "grass", x); }
    // draw order: big things at the back (stable, like JS Array.sort)
    auto order = [](PlantKind k) {
        switch (k) {
            case PlantKind::Tree: case PlantKind::Pine: case PlantKind::Acacia: case PlantKind::Olive: case PlantKind::Palm: return 0;
            case PlantKind::Bush: return 1;
            case PlantKind::Cactus: case PlantKind::Succulent: case PlantKind::Fern: return 2;
            case PlantKind::TallGrass: return 3;
            case PlantKind::Flower: return 4;
            case PlantKind::Grass: return 5;
            default: return 3;
        }
    };
    std::stable_sort(list.begin(), list.end(), [&](const Plant& a, const Plant& c) { return order(a.kind) < order(c.kind); });
    for (const auto& p : list) growRoots(p);
    dirty = true;
}

Plant* Plants::add(Rng& rng, const std::string& kindIn, int x, const std::string& flower) {
    std::string kind = kindIn, tree;
    if (kind == "apple" || kind == "oak" || kind == "birch" || kind == "fig") { tree = kind; kind = "tree"; }
    const int y = world.colTop(x);
    if (y >= world.H - 2 || y <= 4) return nullptr;
    // don't plant on rock / water
    const uint8_t g = world.mat[y * world.W + x];
    if (!MP.soil[g] && g != M::LOOSE) return nullptr;
    Plant p;
    p.id = nextId++;
    p.kind = plantKindFromName(kind);
    p.x = x; p.y = y;
    p.seed = rng.u32();
    p.size = rng.range(0.7, 1.15);
    p.age = rng.range(0, 1);
    p.alive = true;
    p.foodAcc = rng.next();
    p.tree = tree;
    p.flower = flower;
    const bool big = p.kind == PlantKind::Tree || p.kind == PlantKind::Pine || p.kind == PlantKind::Acacia ||
                     p.kind == PlantKind::Olive || p.kind == PlantKind::Palm;
    if (big) p.size = rng.range(0.8, 1.2);
    list.push_back(std::move(p));
    dirty = true;
    return &list.back();
}

void Plants::growRoots(const Plant& p) {
    const int W = world.W;
    int big[4];
    switch (p.kind) {
        case PlantKind::Tree: big[0] = 4; big[1] = 7; big[2] = 30; big[3] = 70; break;
        case PlantKind::Pine: big[0] = 3; big[1] = 5; big[2] = 30; big[3] = 60; break;
        case PlantKind::Acacia: big[0] = 4; big[1] = 6; big[2] = 30; big[3] = 70; break;
        case PlantKind::Olive: big[0] = 3; big[1] = 6; big[2] = 25; big[3] = 55; break;
        case PlantKind::Palm: big[0] = 5; big[1] = 8; big[2] = 12; big[3] = 25; break;
        case PlantKind::Bush: big[0] = 2; big[1] = 3; big[2] = 10; big[3] = 22; break;
        case PlantKind::Cactus: big[0] = 1; big[1] = 2; big[2] = 6; big[3] = 12; break;
        default: return;
    }
    Rng rng(std::array<uint32_t, 4>{p.seed, 7, 11, 13});
    const int roots = rng.irange(big[0], big[1]);
    // recursive random-walk root (exact port of the JS closure)
    struct Walker {
        World& world; Rng& rng; int W;
        void walk(double x, double y, double ang, double len, int thick) {
            for (int s = 0; s < len; s++) {
                ang += rng.range(-0.25, 0.25);
                ang = js::clamp(ang, 0.25, PI - 0.25);
                x += std::cos(ang); y += std::sin(ang) * 0.9;
                const int ix = js::iround(x), iy = js::iround(y);
                if (!world.inb(ix, iy)) return;
                for (int t = 0; t < thick; t++) {
                    const int jx = ix + (t ? 1 : 0);
                    if (!world.inb(jx, iy)) continue;
                    const int i = iy * W + jx;
                    if (MP.soil[world.mat[i]]) { world.mat[i] = M::ROOT; world.shade[i] = static_cast<uint8_t>(rng.integer(256)); }
                    else if (world.mat[i] == M::ROCK || world.mat[i] == M::BEDROCK) return;
                }
                if (thick > 1 && s > len * 0.4) thick = 1;
                if (rng.chance(0.05) && len - s > 8) {
                    const double na = ang + rng.range(-0.9, 0.9);
                    walk(x, y, na, (len - s) * 0.6, 1);
                }
            }
        }
    } walker{world, rng, W};
    for (int r = 0; r < roots; r++) {
        const double a = PI / 2 + rng.range(-1.1, 1.1);
        const double sx = p.x + rng.range(-1.5, 1.5);
        const double len = rng.range(big[2], big[3]) * p.size;
        walker.walk(sx, p.y + 1, a, len, r < 2 ? 2 : 1);
    }
}

double Plants::foodRate(PlantKind kind, int season, bool mild) {
    static const double T[][4] = {
        {0.05, 0.25, 0.35, 0.02},  // grass
        {0.05, 0.5, 1.2, 0.05},    // tallgrass
        {0.05, 0.6, 0.7, 0.0},     // flower
        {0.1, 1.6, 2.4, 0.1},      // bush
        {0.2, 2.5, 5.0, 0.2},      // tree
        {0.1, 0.4, 1.4, 0.8},      // pine
        {0.6, 2.0, 1.5, 0.4},      // acacia
        {0.1, 0.8, 3.5, 1.0},      // olive
        {1.5, 2.2, 1.5, 1.2},      // palm
        {0.1, 0.4, 0.2, 0.05},     // succulent
        {0.2, 0.9, 0.3, 0.05},     // cactus
        {0, 0.05, 0.05, 0},        // fern
    };
    const auto& t = T[size_t(kind)];
    return mild && season == 3 ? t[0] : t[season];
}

void Plants::update(Rng& rng, int season, double droughtDaysV, double mastDaysV, double dtDays) {
    const double drought = droughtDaysV > 2 ? 0.4 : 1;
    const double mast = mastDaysV > 0 ? 2.2 : 1;
    const int W = world.W;
    for (size_t k = 0; k < list.size(); k++) {
        Plant& p = list[k];
        if (!p.alive) continue;
        // buried plants die (e.g. under an ant mound)
        const int bi = (p.y - 1) * W + p.x;
        const uint8_t bm = world.mat[bi];
        if (MP.solid[bm] && bm != M::SNOW && bm != M::LITTER) {
            if (rng.chance(0.02)) { p.alive = false; dirty = true; continue; }
        }
        const double r = foodRate(p.kind, season, mildWinter) * drought * mast * (p.tree == "birch" ? 0.3 : 1);
        if (r <= 0) continue;
        p.foodAcc += r * dtDays * (0.5 + p.size * 0.5);
        while (p.foodAcc >= 1) {
            p.foodAcc -= 1;
            dropFood(p, rng);
        }
        // autumn leaf fall
        if (season == 2 && p.kind == PlantKind::Tree && !mildWinter && rng.chance(0.25 * dtDays * 40)) {
            const uint8_t s = static_cast<uint8_t>(rng.integer(4));
            drop(p, rng, M::LITTER, s);
        }
    }
    // occasional new sprouts in spring / early summer
    if ((season == 0 || season == 1) && rng.chance(0.6 * dtDays * 10)) {
        const bool grass = rng.chance(0.65);
        const int x = rng.irange(3, W - 4);
        std::string fl;
        if (!grass) fl = rng.pick(biome->flowers);
        Plant* p = add(rng, grass ? "grass" : "flower", x, fl);
        if (p) { p->size *= 0.6; p->age = 0; }
    }
    // remove dead small plants, keep list tidy
    if (rng.chance(0.01)) list.erase(std::remove_if(list.begin(), list.end(), [](const Plant& p) { return !p.alive; }), list.end());
}

void Plants::dropFood(Plant& p, Rng& rng) {
    uint8_t ft = FoodT::SEED;
    if (p.kind == PlantKind::Tree) ft = (p.tree == "oak" || p.tree == "birch") ? FoodT::SEED : FoodT::BERRY;
    else if (p.kind == PlantKind::Bush || p.kind == PlantKind::Cactus || p.kind == PlantKind::Palm || p.kind == PlantKind::Olive) ft = FoodT::BERRY;
    else if (p.kind == PlantKind::TallGrass) ft = FoodT::GRAIN;
    const int n = ft == FoodT::BERRY && (p.kind == PlantKind::Tree || p.kind == PlantKind::Palm) ? rng.irange(2, 5) : 1;
    for (int k = 0; k < n; k++) drop(p, rng, M::FOOD, ft);
}

bool Plants::drop(Plant& p, Rng& rng, uint8_t m, uint8_t s) {
    const int W = world.W;
    PlantBounds b = p.hasBounds ? p.bounds : PlantBounds{p.x - 2, p.x + 2, p.y - 8, p.y - 1};
    for (int tries = 0; tries < 6; tries++) {
        const int x = rng.irange(b.x0, b.x1);
        const int y = rng.irange(b.y0, std::max(b.y0, b.y1));
        if (!world.inb(x, y)) continue;
        const int i = y * W + x;
        if (world.mat[i] == M::AIR && world.bg[i] == 0) { world.set(i, m, s); return true; }
    }
    return false;
}

} // namespace ant
