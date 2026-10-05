#include "sim/Colony.h"

#include <algorithm>
#include <cmath>
#include <set>

#include "core/JsMath.h"
#include "core/Rng.h"
#include "sim/Creatures.h"
#include "sim/Data.h"
#include "sim/Nav.h"
#include "sim/Nest.h"
#include "sim/Physics.h"
#include "sim/Plants.h"
#include "sim/Sim.h"
#include "sim/Story.h"
#include "sim/Weather.h"
#include "sim/World.h"

namespace ant {

void antUpdate(Ant& a, Colony& col, Sim& sim);   // AntBehavior.cpp

namespace {

const std::array<UpgradeDef, size_t(Up::Count)> UPGRADES = {{
    {Up::Walls, "walls", "Packed Walls", 40, 15, "Workers cement tunnel walls with saliva and clay. Cave-ins happen 65% less often."},
    {Up::Trails, "trails", "Strong Trails", 50, 30, "Pheromone trails last twice as long and foragers move 15% faster."},
    {Up::Fertility, "fertility", "Royal Jelly", 70, 30, "A pampered queen lays 50% more eggs."},
    {Up::WeatherSense, "weatherSense", "Weather Sense", 80, 40, "Earlier storm warnings. Foragers rush home and workers plug the entrances before a storm hits."},
    {Up::Thermo, "thermo", "Brood Thermoregulation", 90, 60, "Nurses keep brood at the ideal temperature: brood grows 30% faster and survives cold snaps."},
    {Up::Rafting, "rafting", "Flood Instinct", 100, 60, "Ants survive 3x longer underwater and nurses evacuate brood from flooding chambers."},
    {Up::Soldiers, "soldiers", "Soldier Caste", 120, 80, "Raise big-headed soldiers that hunt down intruders. Set the soldier share in Colony."},
    {Up::Granary, "granary", "Dry Granary", 110, 90, "Food chambers are lined with dry soil: stored food spoils far less and is worth 25% more."},
    {Up::Deep, "deep", "Deep Excavation", 140, 120, "The colony plans a deeper, wider nest with up to 6 entrances."},
    {Up::Aphids, "aphids", "Aphid Herding", 160, 150, "Workers tend aphids on nearby plants for a steady trickle of honeydew."},
    {Up::Nuptial, "nuptial", "Royal Brood", 220, 250, "The colony may raise winged princesses and males for a summer nuptial flight."},
}};

int mealsFor(Caste c) {
    switch (c) {
        case Caste::Soldier: return 3;
        case Caste::Male: return 3;
        case Caste::Princess: return 5;
        default: return 2;
    }
}

double foodValue(uint8_t sub) {
    const double v = sub < FoodT::COUNT ? FOOD_VALUE[sub] : 0;
    return v ? v : 2;   // `AS.FOOD_VALUE[sub] || 2`
}

void banner(Sim& sim, const std::string& text, const std::string& sub, StoryKind kind) {
    SimEvent ev;
    ev.kind = SimEvent::Kind::Banner;
    ev.text = text;
    ev.b = sub;
    ev.storyKind = kind;
    sim.outbox.push_back(std::move(ev));
}

} // namespace

const std::array<UpgradeDef, size_t(Up::Count)>& upgradeDefs() { return UPGRADES; }

const UpgradeDef* upgradeByKey(std::string_view key) {
    for (const auto& u : UPGRADES) if (key == u.key) return &u;
    return nullptr;
}

Colony::Colony(Sim& s, const std::string& start)
    : sim(s), world(*s.world), nest(*s.nest), species(*s.species) {
    spawnInitial(start);
}

bool Colony::has(std::string_view key) const {
    const UpgradeDef* u = upgradeByKey(key);
    return u && has(u->id);
}

// Nurses shuffle brood up toward warm soil by day and down at night, and a big brood pile
// makes its own heat: so brood sits warmer than the bare soil temperature at its depth.
double Colony::broodTemp(double depth) const {
    const Weather& w = *sim.weather;
    const double soil = w.tempAt(depth);
    const double surfaceDay = w.seasonalTemp(sim.time.dayFloat()) + w.climate.diurnal * 0.6;
    const double pileHeat = std::min(4.0, 1 + brood.size() * 0.02);
    return std::max(soil, js::lerp(soil, surfaceDay, 0.5)) + pileHeat;
}

// ---- Setup ---------------------------------------------------------------------------------

void Colony::spawnInitial(const std::string& mode) {
    Rng& rng = sim.rand;
    World& w = world;
    const auto queens = nest.ofType(ChamberType::Queen);
    const Chamber* qc = queens.empty() ? nullptr : queens[0];
    if (mode == "founding") {
        // only the entrance shaft top is open; the queen has to dig her own chamber
        const Entrance& e = nest.entrances[0];
        const int top = w.surf[size_t(e.x)] + 6;
        nest.excavateAll([&](int i) { return !nest.chamberMap[i] && i / w.W < top; });
        Ant& q = addAnt(Caste::Queen, e.x, w.surf[size_t(e.x)] - 1);
        queen = &q;
        q.reserve = 40;
    } else {
        const int qid = qc->id;
        nest.excavateAll([&](int i) { return !nest.chamberMap[i] || nest.chamberMap[i] == qid; });
        const auto qp = floorSpot(*qc, rng);
        queen = &addAnt(Caste::Queen, qp[0], qp[1]);
        const int n = rng.irange(14, 22);
        for (int k = 0; k < n; k++) {
            const auto p = floorSpot(*qc, rng);
            Ant& a = addAnt(Caste::Worker, p[0], p[1]);
            a.age = rng.range(0, 12);
            a.callow = 0;
        }
        // brood at every stage, some pupae close to hatching
        const int nb = rng.irange(10, 16);
        for (int k = 0; k < nb; k++) {
            const uint8_t stage = k < nb * 0.4 ? Stage::EGG : k < nb * 0.75 ? Stage::LARVA : Stage::PUPA;
            Brood& b = newBrood(stage, Caste::Worker);
            b.age = rng.range(0, BROOD_DUR[stage] * 0.9);
            if (stage == Stage::LARVA) b.meals = rng.integer(2);
            placeBrood(b, qc->cx, qc->floorY, qc);
        }
        // a small seed store to get going
        const int seeds = rng.irange(45, 70);
        for (int k = 0; k < seeds; k++) {
            const auto p = floorSpot(*qc, rng);
            const int i = p[1] * w.W + p[0];
            if (w.mat[i] == M::AIR) w.set(i, M::FOOD, FoodT::SEED);
        }
    }
    refreshStores();
}

std::array<int, 2> Colony::floorSpot(const Chamber& c, Rng& rng) const {
    const World& w = world;
    const int W = w.W;
    std::vector<int> floor;
    for (int i : c.cells) if (w.mat[i] == M::AIR && MP.solid[w.mat[i + W]]) floor.push_back(i);
    const int i = !floor.empty() ? rng.pick(floor) : c.cy * W + c.cx;
    return {i % W, i / W};
}

Ant& Colony::addAnt(Caste caste, int x, int y) {
    ants.push_back(std::make_unique<Ant>(makeAnt(nextId++, caste, x, y, species, sim.rand)));
    alive_++;
    if (caste == Caste::Worker || caste == Caste::Soldier) workers_++;
    return *ants.back();
}

Brood& Colony::newBrood(uint8_t stage, Caste caste) {
    auto b = std::make_unique<Brood>();
    b->id = nextId++;
    b->stage = stage;
    b->caste = caste;
    Brood& ref = *b;
    broodById_[ref.id] = &ref;
    brood.push_back(std::move(b));   // (the web version adds it in placeBrood, always right after)
    return ref;
}

Brood* Colony::broodById(int id) {
    const auto it = broodById_.find(id);
    return it == broodById_.end() ? nullptr : it->second;
}

Brood* Colony::broodAtCell(int cell) {
    const auto it = broodAt_.find(cell);
    return it == broodAt_.end() ? nullptr : it->second;
}

void Colony::unplaceBrood(Brood& b) {
    if (broodAtCell(b.cell) == &b) broodAt_.erase(b.cell);
}

Ant* Colony::antById(int id) {
    for (auto& a : ants) if (a->id == id) return a.get();
    return nullptr;
}

// ---- Brood placement -----------------------------------------------------------------------

void Colony::placeBrood(Brood& b, int nx, int ny, const Chamber* chamber) {
    World& w = world;
    const int W = w.W;
    int bestI = -1;
    double bestD = 1e9;
    // first try a dry spot in the given chamber, then any dry spot nearby
    const int cids[2] = {chamber ? chamber->id : 0, 0};
    const int passes = chamber ? 2 : 1;
    for (int pass = 0; pass < passes; pass++) {
        const int cid = cids[pass];
        for (int dy = -7; dy <= 7; dy++) {
            for (int dx = -10; dx <= 10; dx++) {
                const int x = nx + dx, y = ny + dy;
                if (!w.inb(x, y)) continue;
                const int i = y * W + x;
                if (w.mat[i] != M::AIR || broodAt_.count(i) || wetNear(w, i)) continue;
                if (cid && nest.chamberMap[i] != cid) continue;
                const int below = i + W;
                if (!(MP.solid[w.mat[below]] || broodAt_.count(below))) continue;
                const double d = dx * dx + dy * dy * 2 + (dy < 0 ? 4 : 0);
                if (d < bestD) { bestD = d; bestI = i; }
            }
        }
        if (bestI >= 0) break;
    }
    if (bestI < 0) bestI = int(js::clamp(ny, 0, w.H - 1)) * W + int(js::clamp(nx, 0, W - 1));
    if (broodAtCell(b.cell) == &b) broodAt_.erase(b.cell);
    b.cell = bestI; b.x = bestI % W; b.y = bestI / W;
    b.carried = false;
    broodAt_[bestI] = &b;
}

void Colony::pickBrood(Brood& b, Ant& carrier) {
    if (broodAtCell(b.cell) == &b) broodAt_.erase(b.cell);
    b.carried = true;
    carrier.carry = Carry::BROOD;
    carrier.carryRef = b.id;
}

void Colony::killBrood(Brood& b, const std::string& cause) {
    if (!b.alive) return;
    b.alive = false;
    if (broodAtCell(b.cell) == &b) broodAt_.erase(b.cell);
    World& w = world;
    if (!b.carried && b.cell >= 0 && w.mat[b.cell] == M::AIR) w.set(b.cell, M::WASTE, 0);
    stats.causes["brood: " + cause]++;
}

// ---- Death ---------------------------------------------------------------------------------

void Colony::kill(Ant& a, const std::string& cause) {
    if (!a.alive) return;
    a.alive = false;
    alive_--;
    if (a.caste == Caste::Worker || a.caste == Caste::Soldier) workers_--;
    stats.died++;
    stats.causes[cause]++;
    if (sim.storyKeeper) sim.storyKeeper->death(a, cause);
    World& w = world;
    const int W = w.W;
    if (a.carry == Carry::BROOD && a.carryRef) {
        if (Brood* b = broodById(a.carryRef)) { b->carried = false; placeBrood(*b, a.x, a.y, nullptr); }
    }
    // leave a body behind
    const int i = a.y * W + a.x;
    if (cause != "flew away" && cause != "eaten" && w.inb(a.x, a.y)) {
        if (w.mat[i] == M::AIR) w.set(i, M::CORPSE, 0);
        else if (a.y > 0 && w.mat[i - W] == M::AIR) w.set(i - W, M::CORPSE, 0);
    }
    if (&a == queen) {
        queen = nullptr;
        banner(sim, "THE QUEEN HAS DIED", "Cause: " + cause + ". Without her, no new eggs will be laid.", StoryKind::Bad);
        StoryOpts o;
        o.kind = StoryKind::Bad; o.icon = "queen"; o.x = a.x; o.y = a.y; o.major = true;
        storyEvent(sim, "The queen has died (" + cause + "). No new eggs will be laid.", o);
    }
    // M5: the inspector is told when the selected ant dies
}

void Colony::lightningAt(int x, int y) {
    for (auto& a : ants) {
        if (a->alive && world.bg[a->y * world.W + a->x] == 0 && std::abs(a->x - x) < 6 && std::abs(a->y - y) < 8) kill(*a, "lightning");
    }
}

// ---- Per tick ------------------------------------------------------------------------------

void Colony::update() {
    const int64_t t = sim.time.tick;
    for (size_t k = 0; k < ants.size(); k++) {
        Ant& a = *ants[k];
        if (a.alive) antUpdate(a, *this, sim);
    }
    if (t % 30 == 0) slowUpdate(30.0 / DAY_TICKS);
    if (t % 90 == 45) allocate();
    if (t % 600 == 300) {
        std::erase_if(ants, [](const std::unique_ptr<Ant>& a) { return !a->alive; });
        for (const auto& b : brood) if (!b->alive) broodById_.erase(b->id);
        std::erase_if(brood, [](const std::unique_ptr<Brood>& b) { return !b->alive; });
    }
    const int day = sim.time.day();
    if (day != lastDay) { lastDay = day; dailyRecord(); }
}

void Colony::refreshStores() {
    const auto& mat = world.mat;
    const auto& sub = world.sub;
    std::vector<int> cells;
    double units = 0;
    const double mult = has(Up::Granary) ? 1.25 : 1;
    for (const auto& c : nest.chambers) {
        if (c->type == ChamberType::Midden) continue;
        for (int i : c->cells) {
            if (mat[i] == M::FOOD) {
                cells.push_back(i);
                double v = foodValue(sub[i]);
                if (sub[i] == FoodT::SEED || sub[i] == FoodT::GRAIN) v *= species.seedBonus;
                units += v * mult;
            }
        }
    }
    foodCells = std::move(cells);
    foodUnits = int(js::round(units));
}

double Colony::consumeGrain() {
    World& w = world;
    Rng& rng = sim.rand;
    for (int tries = 0; tries < 6 && !foodCells.empty(); tries++) {
        const int k = rng.integer(int(foodCells.size()));
        const int i = foodCells[size_t(k)];
        foodCells[size_t(k)] = foodCells.back();
        foodCells.pop_back();
        if (w.mat[i] != M::FOOD) continue;
        double v = foodValue(w.sub[i]);
        if (w.sub[i] == FoodT::SEED || w.sub[i] == FoodT::GRAIN) v *= species.seedBonus;
        v *= has(Up::Granary) ? 1.25 : 1;
        w.set(i, M::AIR, 0);
        return v;
    }
    return 0;
}

// spend food units on upgrades
bool Colony::spend(double units) {
    double got = 0;
    refreshStores();
    while (got < units) {
        const double v = consumeGrain();
        if (!v) break;
        got += v;
    }
    refreshStores();
    return got >= units;
}

bool Colony::buy(Up id) {
    const UpgradeDef& u = UPGRADES[size_t(id)];
    if (has(id)) return false;
    if (population() < u.pop || foodUnits < u.cost) return false;
    if (!spend(u.cost)) return false;
    upgrades |= 1u << unsigned(id);
    if (id == Up::Walls) sim.physics->collapseMul = 0.35;
    StoryOpts o;
    o.kind = StoryKind::Good; o.icon = "upgrade";
    if (queen) { o.x = queen->x; o.y = queen->y; }
    storyEvent(sim, std::string("Upgrade unlocked: ") + u.name + ".", o);
    return true;
}

void Colony::slowUpdate(double dt) {
    World& w = world;
    Rng& rng = sim.rand;
    const Weather& weather = *sim.weather;
    const int season = sim.time.season();
    refreshStores();

    // --- food consumption ---
    const double coldFactor = weather.temp < 8 ? 0.35 : 1;
    double need = 0;
    for (const auto& a : ants) {
        if (!a->alive) continue;
        need += a->caste == Caste::Queen ? 1.6 : a->caste == Caste::Soldier ? 0.38 : a->caste == Caste::Worker ? 0.24 : 0.4;
    }
    foodDebt += need * dt * coldFactor;
    int guard = 0;
    while (foodDebt >= 1 && guard++ < 50) {
        const double v = consumeGrain();
        if (!v) break;
        foodDebt -= v;
    }
    if (foodDebt > 3) {
        starving += dt;
        foodDebt = 3;
    } else {
        starving = std::max(0.0, starving - dt * 2);
    }
    if (starving > 0.6) {
        for (size_t k = 0; k < ants.size(); k++) {
            Ant& a = *ants[k];
            if (!a.alive) continue;
            const double p = (a.caste == Caste::Queen ? 0.05 : 0.5) * dt * std::min(3.0, starving);
            if (rng.chance(p)) kill(a, "starvation");
        }
    }

    // --- queen lays eggs ---
    Ant* q = queen;
    if (q && q->alive && !(workers() == 0 && brood.size() >= 12)) {
        const int pop = workers();
        const double t = broodTemp(nest.depthAt(q->x, q->y));
        const double tf = js::clamp((t - 4) / 14, 0.1, 1.15);
        const double sfs[4] = {1, 1.2, 0.55, sim.biome->climate.snow ? 0.05 : 0.5};
        const double sf = sfs[season];
        const double ff = workers() == 0 ? 1 : js::clamp(foodUnits / (pop * 0.6 + 12), 0.08, 1.2);
        const double cap = pop * 1.1 + 18;
        const double room = brood.size() < cap ? 1 : 0.1;
        const double rate = species.eggRate * (10 + std::min(pop, 900) * 0.11) * tf * sf * ff * room * (has(Up::Fertility) ? 1.5 : 1) *
                            (starving > 0 ? 0.2 : 1);
        eggAcc += rate * dt;
        while (eggAcc >= 1) {
            eggAcc -= 1;
            Brood& b = newBrood(Stage::EGG, chooseCaste());
            if (sim.storyKeeper) sim.storyKeeper->eggs++;
            const Chamber* qc = nest.chamberAt(q->x, q->y);
            placeBrood(b, q->x, q->y, qc);
        }
    }

    // --- brood development ---
    const double thermo = has(Up::Thermo) ? 1.3 : 1;
    const bool noWorkers = workers() == 0;
    int hungry = 0;
    for (size_t k = 0; k < brood.size(); k++) {
        Brood& b = *brood[k];
        if (!b.alive) continue;
        const int mi = b.cell;
        if (!b.carried && w.mat[mi] == M::WATER) {
            b.wet += dt;
            if (b.wet > (has(Up::Rafting) ? 0.4 : 0.18)) { killBrood(b, "drowned"); continue; }
        } else {
            b.wet = std::max(0.0, b.wet - dt);
        }
        if (!b.carried && MP.solid[w.mat[mi]] && w.mat[mi] != M::FOOD) {
            // buried by a cave-in
            if (rng.chance(dt * 8)) { killBrood(b, "crushed"); continue; }
        }
        double T = broodTemp(nest.depthAt(b.x, b.y));
        if (has(Up::Thermo)) T = js::lerp(T, 27, 0.5);
        const double rate = js::clamp((T - 2) / 18, 0.25, 1.3) * (T > 38 ? 0.4 : 1) * thermo;
        b.age += dt * rate;
        if (T < -2 && !has(Up::Thermo) && rng.chance(dt * 0.6)) { killBrood(b, "froze"); continue; }
        if (b.stage == Stage::EGG) {
            if (b.age >= BROOD_DUR[0]) { b.stage = Stage::LARVA; b.age = 0; }
        } else if (b.stage == Stage::LARVA) {
            const int needM = mealsFor(b.caste);
            if (noWorkers && b.age > BROOD_DUR[1] * 0.5) b.meals = needM;   // founding queen feeds from her reserves
            b.hungry = b.meals < std::ceil(needM * std::min(1.0, (b.age + 0.4) / BROOD_DUR[1]));
            if (b.hungry) hungry++;
            if (b.age >= BROOD_DUR[1] && b.meals >= needM) { b.stage = Stage::PUPA; b.age = 0; b.hungry = false; }
            else if (b.age > BROOD_DUR[1] * 2.6) { killBrood(b, "starved"); continue; }
        } else if (b.stage == Stage::PUPA) {
            if (b.age >= BROOD_DUR[2]) eclose(b);
        }
    }
    hungryLarvae = hungry;

    // --- misplaced brood (eggs by the queen, flooded, or stranded) ---
    bool anyBroodCh = false;
    for (const Chamber* c : nest.ofType(ChamberType::Brood))
        for (int i : c->cells) if (navWalkable(w, i)) { anyBroodCh = true; break; }
    std::vector<int> pick;
    std::set<int> seen;
    auto add = [&](int j) { if (seen.insert(j).second) pick.push_back(j); };
    for (const auto& bp : brood) {
        Brood& b = *bp;
        if (!b.alive || b.carried) continue;
        const int ch = nest.chamberMap[b.cell];
        const Chamber* ct = ch ? nest.byId(ch) : nullptr;
        const bool wet = w.mat[b.cell + 1] == M::WATER || w.mat[b.cell - 1] == M::WATER || w.mat[b.cell - w.W] == M::WATER || w.mat[b.cell] == M::WATER;
        b.misplaced = (anyBroodCh && (!ct || ct->type != ChamberType::Brood)) || wet;
        if (b.misplaced) {
            for (int k = 0; k < 8; k++) {
                const int j = b.cell + NAV_DY[k] * w.W + NAV_DX[k];
                if (navWalkable(w, j)) add(j);
            }
            if (navWalkable(w, b.cell)) add(b.cell);
        }
    }
    pickupWork = std::move(pick);

    // --- foraging conditions ---
    const double daylight = sim.time.daylight();
    const bool cold = weather.temp < (4 + (1 - species.coldTol) * 8);
    const bool hot = weather.temp > 40 + species.droughtTol * 6;
    canForage = daylight > 0.2 && weather.rain < 0.12 && !cold && !hot && !nest.plugged && !dead;

    // --- recruitment spots decay ---
    for (FoodSpot& s : foodSpots) s.s *= std::pow(0.5, dt * 6);
    std::erase_if(foodSpots, [](const FoodSpot& s) { return !(s.s > 0.05); });

    // --- aphid honeydew ---
    if (has(Up::Aphids) && season != 3) {
        const auto& e = nest.entrances;
        auto nearNest = [&](const Plant& p) { return std::any_of(e.begin(), e.end(), [&](const Entrance& en) { return std::abs(en.x - p.x) < 220; }); };
        for (const Plant& p : sim.plants->list) {
            if (!p.alive || !(p.kind == PlantKind::Bush || p.kind == PlantKind::Tree || p.kind == PlantKind::TallGrass)) continue;
            if (!nearNest(p)) continue;
            honeyAcc += dt * (p.kind == PlantKind::Tree ? 2 : 0.8);
        }
        std::vector<Plant*> plants;
        for (Plant& p : sim.plants->list)
            if (p.alive && (p.kind == PlantKind::Bush || p.kind == PlantKind::Tree) && nearNest(p)) plants.push_back(&p);
        while (honeyAcc >= 1 && !plants.empty()) {
            honeyAcc -= 1;
            sim.plants->drop(*rng.pick(plants), rng, M::FOOD, FoodT::HONEY);
        }
        if (plants.empty()) honeyAcc = 0;
    }

    // --- weather sense: plug entrances before storms ---
    const bool severe = weatherSevere(weather.state);
    if (has(Up::WeatherSense)) {
        const bool warned = weather.warned && weatherSevere(weather.next);
        if ((warned || severe) && !nest.plugged) {
            plugTimer += dt;
            if (plugTimer > 0.03) {
                nest.plugEntrances();
                StoryOpts o;
                o.icon = "barrier";
                if (!nest.entrances.empty()) { o.x = nest.entrances[0].x; o.y = nest.entrances[0].y; }
                storyEvent(sim, "Workers plug the entrances against the storm.", o);
            }
        } else if (!warned && !severe && nest.plugged && weather.rain < 0.08) {
            plugTimer -= dt;
            if (plugTimer < -0.12) {
                nest.unplugEntrances();
                plugTimer = 0;
                StoryOpts o;
                o.icon = "door";
                if (!nest.entrances.empty()) { o.x = nest.entrances[0].x; o.y = nest.entrances[0].y; }
                storyEvent(sim, "The storm has passed: entrances are being reopened.", o);
            }
        }
    }

    scanTrash();
    checkFlight();

    const int pop = population();
    if (pop > stats.peak) stats.peak = pop;
    if (!dead && pop == 0 && brood.empty()) {
        dead = true;
        banner(sim, "THE COLONY HAS PERISHED", "Start a new world from the menu (Esc or Panel → Game).", StoryKind::Bad);
        StoryOpts o;
        o.kind = StoryKind::Bad; o.icon = "grave"; o.major = true;
        storyEvent(sim, "The colony has perished after " + std::to_string(sim.dayNumber()) + " days.", o);
    }
}

Caste Colony::chooseCaste() {
    Rng& rng = sim.rand;
    const int season = sim.time.season();
    if (has(Up::Nuptial) && (season == 0 || season == 1) && population() > 220 && foodUnits > population() * 0.4 && flightYear != sim.time.year()) {
        if (rng.chance(0.1)) return rng.chance(0.55) ? Caste::Male : Caste::Princess;
    }
    if (has(Up::Soldiers) && rng.chance(soldierRatio)) return Caste::Soldier;
    return Caste::Worker;
}

void Colony::eclose(Brood& b) {
    if (broodAtCell(b.cell) == &b) broodAt_.erase(b.cell);
    b.alive = false;
    Ant& a = addAnt(b.caste, b.x, b.y);
    a.callow = 1;
    stats.born++;
    if (b.caste == Caste::Princess || b.caste == Caste::Male) a.task = Task::Rest;
    // a few first-time moments worth telling
    if (StoryKeeper* sk = sim.storyKeeper.get()) {
        const std::string key = casteKey(b.caste);
        if (!sk->firsts.count(key)) {
            sk->firsts.insert(key);
            const char* txt = b.caste == Caste::Worker ? "The first new worker has hatched! Pale and soft, she starts by nursing."
                              : b.caste == Caste::Soldier ? "The first big-headed soldier has hatched."
                              : b.caste == Caste::Princess ? "A winged princess has emerged from her cocoon."
                              : b.caste == Caste::Male ? "The first winged male has emerged."
                                                       : nullptr;
            if (txt) {
                StoryOpts o;
                o.kind = StoryKind::Good; o.x = a.x; o.y = a.y;
                o.icon = b.caste == Caste::Soldier ? "shield" : b.caste == Caste::Worker ? "hatch" : "wings";
                storyEvent(sim, txt, o);
            }
        }
    }
}

void Colony::scanTrash() {
    const World& w = world;
    const int W = w.W;
    const auto& mat = w.mat;
    if (sim.time.tick % 90 != 0) return;
    // bounding box of the nest
    double x0 = W, x1 = 0, y0 = w.H, y1 = 0;
    for (const Pt& p : nest.tunnelPts) {
        if (p[0] < x0) x0 = p[0];
        if (p[0] > x1) x1 = p[0];
        if (p[1] < y0) y0 = p[1];
        if (p[1] > y1) y1 = p[1];
    }
    for (const auto& c : nest.chambers) { x0 = std::min<double>(x0, c->cx - c->rx); x1 = std::max<double>(x1, c->cx + c->rx); y1 = std::max<double>(y1, c->cy + c->ry); }
    for (const Entrance& e : nest.entrances) { x0 = std::min<double>(x0, e.x - 40); x1 = std::max<double>(x1, e.x + 40); y0 = std::min<double>(y0, w.surf[size_t(e.x)] - 25); }
    const int ix0 = std::max(1, int(std::floor(x0)) - 4), ix1 = std::min(W - 2, int(std::ceil(x1)) + 4);
    const int iy0 = std::max(1, int(std::floor(y0)) - 4), iy1 = std::min(w.H - 2, int(std::ceil(y1)) + 4);
    std::vector<int> work;
    std::set<int> seen;
    int count = 0;
    for (int y = iy0; y <= iy1; y++) {
        for (int x = ix0; x <= ix1; x++) {
            const int i = y * W + x;
            const uint8_t m = mat[i];
            if (m != M::CORPSE && m != M::WASTE && m != M::FOOD) continue;
            const int ch = nest.chamberMap[i];
            if (m == M::FOOD) {
                // stray food inside the nest (not in a chamber) gets tidied into the granary
                if (w.bg[i] == 0 || ch) continue;
            } else if (ch) {
                const Chamber* c = nest.byId(ch);
                if (c && c->type == ChamberType::Midden) continue;
            }
            // refuse outside only counts when it's right by an entrance (the outdoor midden heap is further out)
            if (w.bg[i] == 0 && std::none_of(nest.entrances.begin(), nest.entrances.end(), [x](const Entrance& e) { return std::abs(x - e.x) < 16; })) continue;
            count++;
            for (int k = 0; k < 8; k++) {
                const int j = i + NAV_DY[k] * W + NAV_DX[k];
                if (navWalkable(w, j) && seen.insert(j).second) work.push_back(j);
            }
        }
    }
    trashWork = std::move(work);
    trashCount = count;
}

void Colony::addSpot(double x, double y) {
    for (FoodSpot& s : foodSpots) {
        if (std::fabs(s.x - x) < 8) { s.s = std::min(3.0, s.s + 0.6); s.x = x; s.y = y; return; }
    }
    foodSpots.push_back({x, y, 1});
}

// ---- Task allocation by age (young nurse, middle-aged dig, old forage) -----------------------
void Colony::allocate() {
    Rng& rng = sim.rand;
    std::vector<Ant*> workerList, soldiers;
    for (auto& a : ants) {
        if (!a->alive) continue;
        if (a->caste == Caste::Worker) workerList.push_back(a.get());
        else if (a->caste == Caste::Soldier) soldiers.push_back(a.get());
    }
    const int pop = int(workerList.size());
    const int threats = sim.creatures ? sim.creatures->threatCount() : 0;
    const Priority& pr = priority;
    double nurseN = !brood.empty() ? js::clamp(brood.size() * 0.16 + pickupWork.size() * 0.08 + 1, 1, pop * 0.4) : std::min(1, pop);
    double digN = !nest.frontier.empty() ? js::clamp(nest.frontier.size() * 0.35, 2, pop * 0.4) : 0;
    const double trashN = trashCount > 0 ? js::clamp(trashCount * 0.35, 1, pop * 0.12) : 0;
    const double needF = js::clamp(1 - foodUnits / (pop * 3.0 + 40), 0, 1);
    double forageN = canForage ? pop * (0.22 + 0.25 * needF) : 0;
    const double scoutN = canForage ? std::max(1.0, js::round(pop * 0.035)) : 0;
    const double defendN = threats ? std::min(pop * 0.5, threats * 12.0) : 0;
    nurseN *= pr.nurse; digN *= pr.dig; forageN *= pr.forage;
    const double sum = nurseN + digN + trashN + forageN + scoutN + defendN;
    const double scale = sum > pop ? pop / sum : 1;
    std::array<int, size_t(Task::Count)> want{};
    want[size_t(Task::Nurse)] = int(js::round(nurseN * scale));
    want[size_t(Task::Trash)] = int(js::round(trashN * scale));
    want[size_t(Task::Dig)] = int(js::round(digN * scale));
    want[size_t(Task::Defend)] = int(js::round(defendN * scale));
    want[size_t(Task::Scout)] = int(js::round(scoutN * scale));
    want[size_t(Task::Forage)] = int(js::round(forageN * scale));
    std::stable_sort(workerList.begin(), workerList.end(), [](const Ant* a, const Ant* b) { return a->age < b->age; });
    std::array<int, size_t(Task::Count)> counts{};
    // youngest first into the order below; oldest end up foraging
    auto assign = [&](Ant& a, Task task) {
        if (a.carry && a.task != task) { counts[size_t(a.task)]++; return; }
        if (a.task != task) { a.task = task; a.state = AntState::None; a.target = -1; a.dumpX = -1; }
        counts[size_t(task)]++;
    };
    // foragers are drawn from the old end of the list
    const int nForage = want[size_t(Task::Forage)] + want[size_t(Task::Scout)];
    const int split = std::max(0, pop - nForage);
    size_t k = 0;
    const size_t youngN = size_t(split);
    for (Task t : {Task::Nurse, Task::Trash, Task::Dig, Task::Defend}) {
        for (int n = 0; n < want[size_t(t)] && k < youngN; n++) assign(*workerList[k++], t);
    }
    while (k < youngN) assign(*workerList[k++], Task::Rest);
    for (size_t j = youngN; j < workerList.size(); j++) assign(*workerList[j], int(j - youngN) < want[size_t(Task::Scout)] ? Task::Scout : Task::Forage);
    for (Ant* s : soldiers) {
        if (s->carry) continue;
        const Task t = threats ? Task::Defend : (rng.chance(0.5) ? Task::Dig : Task::Rest);
        if (s->task != t && !(s->task == Task::Dig && t == Task::Rest)) { s->task = t; s->state = AntState::None; }
    }
    // queen founding: dig her chamber alone
    if (queen && queen->alive) {
        const auto qs = nest.ofType(ChamberType::Queen);
        const bool dugQ = !qs.empty() && std::any_of(qs[0]->cells.begin(), qs[0]->cells.end(), [&](int i) { return world.mat[i] == M::AIR; });
        queen->task = pop == 0 && !dugQ ? Task::Dig : Task::Queen;
    }
    taskCounts = counts;
}

// ---- Nuptial flight ------------------------------------------------------------------------
void Colony::checkFlight() {
    const Time& time = sim.time;
    const Weather& weather = *sim.weather;
    std::vector<Ant*> alates;
    for (auto& a : ants) if (a->alive && (a->caste == Caste::Male || a->caste == Caste::Princess)) alates.push_back(a.get());
    if (flightActive) {
        if (std::none_of(alates.begin(), alates.end(), [](const Ant* a) { return a->task == Task::Flight; })) flightActive = false;
        return;
    }
    if (alates.size() < 6 || flightYear == time.year()) return;
    const bool goodDay = (time.season() == 1 || (time.season() == 0 && time.dayOfSeason() > 6)) && time.hour() > 10 && time.hour() < 16 &&
                         weather.rain < 0.02 && weather.wind < 0.5 && weather.temp > 17;
    if (goodDay && sim.rand.chance(0.04)) {
        flightYear = time.year();
        flightActive = true;
        stats.flights++;
        for (Ant* a : alates) { a->task = Task::Flight; a->state = AntState::None; }
        const std::string n = std::to_string(alates.size());
        banner(sim, "NUPTIAL FLIGHT", n + " winged princesses and males take to the sky.", StoryKind::Good);
        StoryOpts o;
        o.kind = StoryKind::Good; o.icon = "wings"; o.major = true;
        if (!nest.entrances.empty()) { o.x = nest.entrances[0].x; o.y = nest.entrances[0].y - 10; }
        storyEvent(sim, "Nuptial flight! " + n + " winged princesses and males take to the sky.", o);
    }
}

void Colony::dailyRecord() {
    int broodN = 0;
    for (const auto& b : brood) if (b->alive) broodN++;
    history.push_back({sim.time.day() - sim.startDay + 1, population(), broodN, foodUnits, int(js::round(nest.pct * 100))});
    if (history.size() > 400) history.erase(history.begin());
}

Ant* Colony::antAt(double x, double y, double r) {
    Ant* best = nullptr;
    double bd = r * r + 0.01;
    for (auto& a : ants) {
        if (!a->alive) continue;
        const double d = (a->x - x) * (a->x - x) + (a->y - y) * (a->y - y);
        if (d < bd) { bd = d; best = a.get(); }
    }
    return best;
}

Brood* Colony::broodNear(double x, double y, double r) {
    Brood* best = nullptr;
    double bd = r * r + 0.01;
    for (auto& b : brood) {
        if (!b->alive || b->carried) continue;
        const double d = (b->x - x) * (b->x - x) + (b->y - y) * (b->y - y);
        if (d < bd) { bd = d; best = b.get(); }
    }
    return best;
}

} // namespace ant
