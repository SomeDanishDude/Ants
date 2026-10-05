#include "sim/Events.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "core/JsMath.h"
#include "core/Rng.h"
#include "sim/Colony.h"
#include "sim/Creatures.h"
#include "sim/Data.h"
#include "sim/Nest.h"
#include "sim/Plants.h"
#include "sim/Sim.h"
#include "sim/Story.h"
#include "sim/Weather.h"
#include "sim/World.h"

namespace ant {

namespace {

enum class Ev { DeadInsect, Fruitfall, Spider, Bird, Centipede, Raid, Mole, Heatwave, Drought, ColdSnap, Cloudburst, Mast, Windstorm };
struct EventDef {
    Ev id;
    std::array<double, 4> rate;   // expected occurrences per in-game day, per season
    int minPop = 0;
    bool day = false, dryBias = false, stormBias = false;
};
const EventDef EVENTS[] = {
    {Ev::DeadInsect, {1.4, 1.6, 1.1, 0.15}},
    {Ev::Fruitfall, {0.05, 0.35, 0.6, 0.02}},
    {Ev::Spider, {0.22, 0.3, 0.22, 0.03}, 30},
    {Ev::Bird, {0.5, 0.6, 0.45, 0.25}, 15, true},
    {Ev::Centipede, {0.05, 0.1, 0.09, 0.01}, 60},
    {Ev::Raid, {0.03, 0.07, 0.05, 0}, 120},
    {Ev::Mole, {0.03, 0.025, 0.035, 0.01}, 60},
    {Ev::Heatwave, {0.01, 0.12, 0.02, 0}},
    {Ev::Drought, {0.01, 0.05, 0.03, 0}, 0, false, true},
    {Ev::ColdSnap, {0.06, 0.0, 0.07, 0.08}},
    {Ev::Cloudburst, {0.04, 0.05, 0.04, 0.02}, 0, false, false, true},
    {Ev::Mast, {0, 0.03, 0.12, 0}},
    {Ev::Windstorm, {0.04, 0.03, 0.06, 0.05}},
};

bool fruitPlant(const Plant& p) {
    return p.alive && (p.kind == PlantKind::Tree || p.kind == PlantKind::Bush || p.kind == PlantKind::Olive || p.kind == PlantKind::Palm);
}

void banner(Sim& sim, const std::string& text, const std::string& sub, StoryKind kind) {
    SimEvent ev;
    ev.kind = SimEvent::Kind::Banner;
    ev.text = text; ev.b = sub; ev.storyKind = kind;
    sim.outbox.push_back(std::move(ev));
}

// story line, optionally with a banner (a banner makes it a major event)
void say(Sim& sim, const std::string& text, StoryKind kind, const std::string& bannerText, StoryOpts loc) {
    loc.kind = kind;
    if (!bannerText.empty()) loc.major = true;
    storyEvent(sim, text, loc);
    if (!bannerText.empty()) banner(sim, bannerText, text, kind);
}

} // namespace

Events::Events(Sim& s) : sim(s) {}

double Events::nestX() const {
    if (sim.nest && !sim.nest->entrances.empty()) return sim.nest->entrances[0].x;
    return sim.world->W / 2.0;
}

void Events::update() {
    const double dt = 1.0 / DAY_TICKS;
    if (mastDays > 0) mastDays -= dt;
    if (droughtDays > 0) droughtDays -= dt;
    if (shiftDays > 0) { shiftDays -= dt; if (shiftDays <= 0) shiftTarget = 0; }
    tempShift += (shiftTarget - tempShift) * 0.0015;
    if (sim.weather->rain > 0.3) recentRain = 0.5;
    else if (recentRain > 0) recentRain -= dt;
    if (wormCooldown > 0) wormCooldown -= dt;
    smallPrey(dt);
    const int64_t hour = int64_t(std::floor(sim.time.tick / HOUR_TICKS));
    if (hour == lastHour) return;
    lastHour = hour;
    if (!enabled) return;
    roll();
}

void Events::roll() {
    Rng& rng = sim.rand;
    const int season = sim.time.season();
    const int pop = sim.colony ? sim.colony->population() : 0;
    const Climate& clim = sim.biome->climate;
    for (const EventDef& ev : EVENTS) {
        double rate = ev.rate[size_t(season)];
        if (!rate) continue;
        if (ev.minPop && pop < ev.minPop) continue;
        if (ev.day && sim.time.daylight() < 0.4) continue;
        if (ev.dryBias) rate *= 0.4 + (1 - clim.humidity) * 2;
        if (ev.stormBias) rate *= 0.5 + clim.storm[size_t(season)] * 3;
        if (season == 3 && !clim.snow) rate = std::max(rate, ev.rate[0] * 0.6);
        if (rng.chance(rate / 24)) {
            switch (ev.id) {
                case Ev::DeadInsect: deadInsect(); break;
                case Ev::Fruitfall: fruitfall(); break;
                case Ev::Spider: spider(); break;
                case Ev::Bird: bird(); break;
                case Ev::Centipede: centipede(); break;
                case Ev::Raid: raid(); break;
                case Ev::Mole: mole(); break;
                case Ev::Heatwave: heatwave(); break;
                case Ev::Drought: drought(); break;
                case Ev::ColdSnap: coldSnap(); break;
                case Ev::Cloudburst: cloudburst(); break;
                case Ev::Mast: mast(); break;
                case Ev::Windstorm: windstorm(); break;
            }
        }
    }
    // worms surface after heavy rain
    if (recentRain > 0 && sim.weather->rain < 0.15 && wormCooldown <= 0 && rng.chance(0.25)) worms();
}

// The everyday food of most ants: springtails, aphids, mites and small caterpillars living in
// the vegetation. They turn up all the time (except in a cold winter), more where it's humid.
void Events::smallPrey(double dt) {
    World& w = *sim.world;
    Rng& rng = sim.rand;
    const int season = sim.time.season();
    const Climate& clim = sim.biome->climate;
    const double sfs[4] = {1, 1.4, 0.9, 0.1};
    double sf = sfs[season];
    if (season == 3 && !clim.snow) sf = 0.6;
    if (sim.weather->temp < 3) sf *= 0.2;
    if (droughtDays > 0) sf *= 0.4;
    const double perDay = (w.W / 100.0) * 12 * sf * (0.5 + clim.humidity);
    preyAcc += perDay * dt;
    if (preyAcc < 1) return;
    preyAcc -= 1;
    const auto& plants = sim.plants->list;
    const Plant* p = !plants.empty() ? &plants[size_t(rng.integer(int(plants.size())))] : nullptr;
    double xf;
    if (p && p->alive) xf = p->x + rng.range(-5, 5);
    else xf = rng.integer(w.W);
    const int x = int(js::clamp(js::round(xf), 1, w.W - 2));
    const int y = w.groundAir(x);
    const int i = y * w.W + x;
    if (w.mat[i] == M::AIR) w.set(i, M::FOOD, FoodT::INSECT);
}

// ---- individual events ---------------------------------------------------------------------

void Events::deadInsect(std::optional<int> xIn) {
    const World& w = *sim.world;
    Rng& rng = sim.rand;
    int x;
    if (xIn) {
        x = *xIn;
    } else {
        const double a = rng.range(-1, 1);
        const double b = rng.range(30, 380);
        x = int(js::clamp(js::round(nestX() + a * b), 10, w.W - 10));
    }
    static const std::vector<std::string> KINDS = {"beetle", "grasshopper", "moth", "caterpillar", "cricket", "fly"};
    const std::string kind = rng.pick(KINDS);
    const int base = kind == "beetle" ? 16 : kind == "grasshopper" ? 22 : kind == "moth" ? 12 : kind == "caterpillar" ? 14 : kind == "cricket" ? 18 : 5;
    const int n = base + rng.irange(-3, 5);
    foodCluster(x, n, FoodT::INSECT, 3);
    StoryOpts o;
    o.x = x; o.y = w.groundAir(x);
    o.icon = kind == "beetle" ? "beetle" : kind == "caterpillar" ? "caterpillar" : kind == "fly" ? "fly" : kind == "moth" ? "moth" : "cricket";
    o.label = "dead " + kind;
    say(sim, "A dead " + kind + " lies on the ground " + (std::fabs(x - nestX()) < 60 ? "near the nest" : "out in the open") + ".", StoryKind::Info, "", o);
}

void Events::foodCluster(int x, int n, uint8_t type, double spread) {
    World& w = *sim.world;
    Rng& rng = sim.rand;
    for (int k = 0; k < n; k++) {
        const int xx = int(js::clamp(js::round(x + rng.range(-spread, spread)), 1, w.W - 2));
        const int yy = w.groundAir(xx) - rng.irange(0, 3);
        const int i = yy * w.W + xx;
        if (w.inb(xx, yy) && w.mat[i] == M::AIR) w.set(i, M::FOOD, type);
    }
}

void Events::fruitfall() {
    Rng& rng = sim.rand;
    std::vector<Plant*> trees;
    for (Plant& p : sim.plants->list) if (fruitPlant(p)) trees.push_back(&p);
    if (trees.empty()) return;
    Plant& p = *rng.pick(trees);
    const int n = rng.irange(4, 12);
    for (int k = 0; k < n; k++) sim.plants->dropFood(p, rng);
    const std::string what = p.kind == PlantKind::Tree ? (p.tree.empty() ? std::string("tree") : p.tree) + " tree" : std::string(plantKindName(p.kind));
    StoryOpts o;
    o.x = p.x; o.y = p.y - 4; o.icon = "apple";
    say(sim, "Ripe fruit falls from a " + what + ".", StoryKind::Info, "", o);
}

void Events::spider(std::optional<double> x) {
    const Creature& c = sim.creatures->spawn(CreatureType::Spider, x);
    StoryOpts o;
    o.x = c.x; o.y = c.y; o.icon = "spider"; o.major = true; o.label = "wolf spider";
    say(sim, "A wolf spider is hunting near the colony!", StoryKind::Bad, "", o);
}

void Events::bird() { sim.creatures->spawn(CreatureType::Bird); }

void Events::centipede(std::optional<double> x) {
    const Creature& c = sim.creatures->spawn(CreatureType::Centipede, x);
    StoryOpts o;
    o.x = c.x; o.y = c.y; o.icon = "centipede"; o.label = "centipede";
    say(sim, "A centipede is looking for a way into the nest!", StoryKind::Bad, "INTRUDER", o);
}

void Events::raid() {
    const World& w = *sim.world;
    Rng& rng = sim.rand;
    const int side = rng.chance(0.5) ? 3 : w.W - 4;
    const int n = rng.irange(10, 26) + std::min(30, (sim.colony ? sim.colony->population() : 0) / 40);
    sim.creatures->raidActive = true;
    for (int k = 0; k < n; k++) {
        const int x = side + (side < 10 ? -1 : 1) * rng.irange(0, 3);
        SpawnOpts so;
        so.acc = -k * 1.2;
        sim.creatures->spawn(CreatureType::Raider, x, std::nullopt, so);
    }
    banner(sim, "RAIDERS!", std::to_string(n) + " ants from a rival colony are marching on the nest.", StoryKind::Bad);
    StoryOpts o;
    o.kind = StoryKind::Bad; o.icon = "swords"; o.x = side; o.y = w.groundAir(side); o.major = true; o.label = std::to_string(n) + " raiders";
    storyEvent(sim, std::to_string(n) + " raiders from a rival colony are marching on the nest!", o);
}

void Events::mole(std::optional<double> yIn) {
    const World& w = *sim.world;
    Rng& rng = sim.rand;
    const int side = rng.chance(0.5) ? -4 : w.W + 4;
    const double yy = yIn ? *yIn : js::round(w.surfBase + rng.range(30, std::min(220.0, w.waterTable - w.surfBase - 30)));
    Creature& c = sim.creatures->spawn(CreatureType::Mole, side, yy);
    c.dir = side < 0 ? 1 : -1;
    banner(sim, "A MOLE IS TUNNELING", "Something big is digging through the soil...", StoryKind::Bad);
    StoryOpts o;
    o.kind = StoryKind::Bad; o.icon = "mole"; o.x = js::clamp(side, 4, w.W - 5); o.y = yy; o.major = true; o.label = "mole";
    storyEvent(sim, "A mole is tunneling toward the nest!", o);
}

void Events::worms() {
    const World& w = *sim.world;
    Rng& rng = sim.rand;
    wormCooldown = 1.5;
    const int n = rng.irange(2, 7);
    bool haveFirst = false;
    double fx = 0, fy = 0;
    for (int k = 0; k < n; k++) {
        const int x = int(js::clamp(js::round(nestX() + rng.range(-260, 260)), 5, w.W - 5));
        SpawnOpts so;
        so.dir = rng.sign();
        const Creature& c = sim.creatures->spawn(CreatureType::Worm, x, w.groundAir(x), so);
        if (!haveFirst || std::fabs(c.x - nestX()) < std::fabs(fx - nestX())) { haveFirst = true; fx = c.x; fy = c.y; }
    }
    StoryOpts o;
    o.x = fx; o.y = fy; o.icon = "worm"; o.label = "worm";
    say(sim, std::to_string(n) + " earthworms crawled out of the soaked ground.", StoryKind::Info, "", o);
}

void Events::heatwave() {
    Rng& rng = sim.rand;
    const double days = rng.range(1, 3);
    sim.weather->force(WeatherState::Heat, days);
    shiftTarget = rng.range(3, 6);
    shiftDays = rng.range(1, 3);
    StoryOpts o;
    o.icon = "fire";
    say(sim, "A heatwave rolls in. The surface is scorching.", StoryKind::Bad, "HEATWAVE", o);
}

void Events::drought() {
    droughtDays = sim.rand.range(4, 11);
    StoryOpts o;
    o.icon = "desert";
    say(sim, "Drought: the rains have stopped coming.", StoryKind::Bad, "DROUGHT", o);
}

void Events::coldSnap() {
    Rng& rng = sim.rand;
    shiftTarget = -rng.range(6, 11);
    shiftDays = rng.range(0.8, 2);
    StoryOpts o;
    o.icon = "snowflake";
    say(sim, "A sudden cold snap chills the land.", StoryKind::Bad, "COLD SNAP", o);
}

void Events::cloudburst() {
    Weather& w = *sim.weather;
    w.next = WeatherState::Deluge;
    w.timeLeft = std::min(w.timeLeft, 0.12);
    w.warned = false;
}

void Events::mast() {
    mastDays = sim.rand.range(3, 7);
    StoryOpts o;
    o.icon = "acorn";
    say(sim, "A mast year: plants are dropping seeds in abundance!", StoryKind::Good, "", o);
}

void Events::windstorm() {
    Rng& rng = sim.rand;
    const double days = rng.range(0.2, 0.5);
    sim.weather->force(WeatherState::Windy, days);
    std::vector<Plant*> trees;
    for (Plant& p : sim.plants->list) if (fruitPlant(p)) trees.push_back(&p);
    for (int k = 0; k < 4 && !trees.empty(); k++) {
        Plant& p = *rng.pick(trees);
        const int n = rng.irange(2, 6);
        for (int j = 0; j < n; j++) sim.plants->dropFood(p, rng);
    }
    StoryOpts o;
    o.icon = "wind";
    say(sim, "Strong winds shake seeds and fruit loose.", StoryKind::Info, "", o);
}

} // namespace ant
