#include "sim/Creatures.h"

#include <algorithm>
#include <cmath>

#include "core/JsMath.h"
#include "core/Rng.h"
#include "sim/Colony.h"
#include "sim/Data.h"
#include "sim/Nav.h"
#include "sim/Nest.h"
#include "sim/Sim.h"
#include "sim/Story.h"
#include "sim/Weather.h"
#include "sim/World.h"

namespace ant {

namespace {

const CreatureDef DEFS[] = {
    {"spider", "Wolf spider", 55, 0.24, 2.6, 40, {2, 6}, 12, 2.5},
    {"centipede", "Centipede", 85, 0.17, 2.2, 30, {5, 10}, 16, 2.5},
    {"mole", "Mole", 600, 0.07, 12, 12, {99, 99}, 0, 5},
    {"bird", "Bird", 999, 0.9, 99, 1, {1, 2}, 0, 3},
    {"worm", "Earthworm", 8, 0.04, 0, 999, {0, 0}, 6, 0},
    {"raider", "Raider ant", 2.4, 0.21, 0.9, 18, {2, 4}, 1, 1.6},
};

std::string lower(std::string s) {
    for (auto& ch : s) ch = char(std::tolower(static_cast<unsigned char>(ch)));
    return s;
}

int ix(double v) { return js::toInt32(v); }   // `v | 0`

} // namespace

const CreatureDef& creatureDef(CreatureType t) { return DEFS[size_t(t)]; }

std::optional<CreatureType> creatureFromKey(const std::string& key) {
    for (size_t i = 0; i < size_t(CreatureType::Count); i++) if (key == DEFS[i].key) return CreatureType(i);
    return std::nullopt;
}

const char* cstateKey(CState s) {
    static const char* K[] = {"approach", "chase", "leave", "dive", "climb"};
    return K[size_t(s)];
}

Creatures::Creatures(Sim& s) : sim(s) {}

int Creatures::threatCount() const {
    int n = 0;
    for (const Creature& c : list) if (c.alive && c.threat) n++;
    return n;
}

Creature* Creatures::nearest(double x, double y, double r) {
    Creature* best = nullptr;
    double bd = r * r + 0.01;
    for (Creature& c : list) {
        if (!c.alive || c.type == CreatureType::Bird || c.type == CreatureType::Worm) continue;
        const double d = (c.x - x) * (c.x - x) + (c.y - y) * (c.y - y);
        if (d < bd) { bd = d; best = &c; }
    }
    return best;
}

Creature* Creatures::at(double x, double y, double r) {
    Creature* best = nullptr;
    double bd = r * r + 0.01;
    for (Creature& c : list) {
        if (!c.alive) continue;
        const double d = (c.x - x) * (c.x - x) + (c.y - y) * (c.y - y);
        if (d < bd) { bd = d; best = &c; }
    }
    return best;
}

Creature* Creatures::byId(int id) {
    for (Creature& c : list) if (c.id == id) return &c;
    return nullptr;
}

Creature& Creatures::spawn(CreatureType type, std::optional<double> xIn, std::optional<double> yIn, const SpawnOpts& extra) {
    const World& w = *sim.world;
    Rng& rng = sim.rand;
    const CreatureDef& d = creatureDef(type);
    const double x = xIn ? *xIn : (rng.chance(0.5) ? 4 : w.W - 5);
    const double y = yIn ? *yIn : (type == CreatureType::Bird ? rng.range(25, w.surfBase * 0.5) : w.groundAir(ix(x)));
    Creature c;
    c.id = nextId++;
    c.type = type;
    c.x = x; c.y = y; c.fx = x; c.fy = y;
    c.hp = d.hp; c.maxHp = d.hp;
    c.dir = x < w.W / 2.0 ? 1 : -1;
    c.appetite = rng.irange(d.appetite[0], d.appetite[1]);
    if (extra.dir) c.dir = *extra.dir;
    if (extra.acc) c.acc = *extra.acc;
    if (type == CreatureType::Mole) { c.fy = y; c.wob = rng.range(0, 6); }
    list.push_back(std::move(c));
    return list.back();
}

void Creatures::lightningAt(int x, int y) {
    for (size_t k = 0; k < list.size(); k++) {
        Creature& c = list[k];
        if (c.alive && c.type != CreatureType::Mole && std::fabs(c.x - x) < 6 && std::fabs(c.y - y) < 8) die(c, "lightning");
    }
}

void Creatures::die(Creature& c, const std::string& cause) {
    if (!c.alive) return;
    c.alive = false;
    World& w = *sim.world;
    const CreatureDef& d = creatureDef(c.type);
    if (c.carry && sim.colony) {
        if (Brood* b = sim.colony->broodById(c.carry); b && b->alive) sim.colony->placeBrood(*b, ix(c.x), ix(c.y), nullptr);
    }
    // the corpse becomes food
    const int n = d.food;
    const uint8_t ft = c.type == CreatureType::Worm ? FoodT::WORM : FoodT::INSECT;
    for (int k = 0; k < n; k++) {
        const int x = int(js::round(c.x + sim.rand.range(-2.5, 2.5)));
        const int y = int(js::round(c.y + sim.rand.range(-2.5, 0.5)));
        if (w.inb(x, y) && w.mat[y * w.W + x] == M::AIR) w.set(y * w.W + x, M::FOOD, ft);
    }
    if (c.type == CreatureType::Raider) {
        if (cause == "ants") raidKilled++;
        return;
    }
    if (cause != "ants") {
        if (c.type == CreatureType::Worm) {
            StoryOpts o;
            o.icon = "worm"; o.x = c.x; o.y = c.y;
            storyEvent(sim, "An earthworm dried out in the sun. Free food!", o);
        }
        return;
    }
    int helpers = 0;
    if (sim.colony)
        for (const auto& a : sim.colony->ants)
            if (a->alive && std::fabs(a->x - c.x) < 4 && std::fabs(a->y - c.y) < 4) helpers++;
    const std::string txt = c.type == CreatureType::Worm
                                ? (helpers > 1 ? std::to_string(helpers) + " ants" : std::string("The ants")) + " killed an earthworm. A feast for the colony!"
                                : "The ants took down a " + lower(d.name) + "! Its body becomes " + std::to_string(n) + " pieces of food.";
    StoryOpts o;
    o.kind = StoryKind::Good; o.icon = c.type == CreatureType::Worm ? "worm" : "swords"; o.x = c.x; o.y = c.y;
    o.major = c.type != CreatureType::Worm; o.label = "+" + std::to_string(n) + " food";
    storyEvent(sim, txt, o);
}

// raids end with a tally instead of one message per raider
void Creatures::checkRaidOver() {
    if (!raidActive) return;
    if (std::any_of(list.begin(), list.end(), [](const Creature& c) { return c.alive && c.type == CreatureType::Raider; })) return;
    raidActive = false;
    const int k = raidKilled;
    raidKilled = 0;
    StoryOpts o;
    o.kind = k ? StoryKind::Good : StoryKind::Info; o.icon = "swords"; o.major = true;
    if (sim.nest && !sim.nest->entrances.empty()) { o.x = sim.nest->entrances[0].x; o.y = sim.nest->entrances[0].y; }
    storyEvent(sim, k ? "The raid is over: the colony killed " + std::to_string(k) + " raiders." : std::string("The raiders have withdrawn."), o);
}

void Creatures::update() {
    if (list.empty()) return;
    for (size_t k = 0; k < list.size(); k++) {
        Creature& c = list[k];
        if (!c.alive) continue;
        c.age++;
        switch (c.type) {
            case CreatureType::Spider: hunter(c, false); break;
            case CreatureType::Centipede: hunter(c, true); break;
            case CreatureType::Raider: hunter(c, true); break;
            case CreatureType::Mole: mole(c); break;
            case CreatureType::Bird: bird(c); break;
            case CreatureType::Worm: worm(c); break;
            default: break;
        }
        if (c.hp <= 0 && c.alive) die(c, c.antDmg > 0.3 ? "ants" : "sun");
    }
    if (sim.time.tick % 300 == 0) {
        std::erase_if(list, [](const Creature& c) { return !c.alive; });
        checkRaidOver();
    }
}

bool Creatures::nearNest(const Creature& c, double r) const {
    for (const Entrance& e : sim.nest->entrances) if (std::fabs(e.x - c.x) < r) return true;
    return false;
}

// Ants swarm whatever is next to them
void Creatures::antsBite(Creature& c) {
    const Colony* col = sim.colony.get();
    if (!col) return;
    double dmg = 0;
    for (const auto& ap : col->ants) {
        const Ant& a = *ap;
        if (!a.alive || a.caste == Caste::Male || a.caste == Caste::Princess) continue;
        const double dx = a.x - c.x, dy = a.y - c.y;
        if (dx * dx + dy * dy <= 6) dmg += (a.caste == Caste::Soldier ? 0.06 : a.task == Task::Defend ? 0.035 : 0.012) * sim.species->strength;
    }
    c.hp -= dmg;
    c.antDmg += dmg;
}

bool Creatures::biteAnt(Creature& c, const CreatureDef& d) {
    Colony* col = sim.colony.get();
    if (!col || c.cd > 0) return false;
    Ant* best = nullptr;
    double bd = d.reach * d.reach + 0.01;
    for (auto& ap : col->ants) {
        Ant& a = *ap;
        if (!a.alive) continue;
        const double dd = (a.x - c.x) * (a.x - c.x) + (a.y - c.y) * (a.y - c.y);
        if (dd < bd) { bd = dd; best = &a; }
    }
    if (!best) return false;
    c.cd = d.cd;
    best->hp -= d.bite;
    SimEvent ev;
    ev.kind = SimEvent::Kind::Effect;
    ev.a = "ring"; ev.x = best->x; ev.y = best->y; ev.life = 10; ev.r0 = 1.5; ev.color = 0xcc3c50e6u;   // rgba(230,80,60,0.8)
    sim.outbox.push_back(std::move(ev));
    if (best->hp <= 0) {
        col->kill(*best, c.type == CreatureType::Raider ? "killed by raiders" : "eaten by a " + lower(d.name));
        c.ate++;
    }
    return true;
}

void Creatures::pushTrail(Creature& c, int x, int y) {
    c.trail.push_front({x, y});
    if (c.trail.size() > 14) c.trail.pop_back();
}

bool Creatures::stepNav(Creature& c, int f) {
    const World& w = *sim.world;
    const int x = ix(c.x), y = ix(c.y);
    const int j = sim.nav->step(f, x, y, sim.rand);
    if (j >= 0) {
        const int nx = j % w.W;
        if (nx != x) c.dir = nx > x ? 1 : -1;
        pushTrail(c, x, y);
        c.x = nx; c.y = j / w.W; c.frame ^= 1;
        return true;
    }
    return false;
}

bool Creatures::surfaceWalk(Creature& c, double tx) {
    const World& w = *sim.world;
    const int W = w.W;
    const int x = ix(c.x), y = ix(c.y);
    int pick = -1;
    double best = std::fabs(x - tx) + 0.5;
    for (int k = 0; k < 8; k++) {
        const int nx = x + NAV_DX[k], ny = y + NAV_DY[k];
        if (!w.inb(nx, ny)) continue;
        const int j = ny * W + nx;
        if (!navWalkable(w, j)) continue;
        const double s = std::fabs(nx - tx) + (MP.solid[w.mat[j + W]] ? 0 : 0.5) + sim.rand.next() * 0.3;
        if (s < best) { best = s; pick = j; }
    }
    if (pick >= 0) {
        pushTrail(c, x, y);
        const int nx = pick % W;
        if (nx != x) c.dir = nx > x ? 1 : -1;
        c.x = nx; c.y = pick / W; c.frame ^= 1;
        return true;
    }
    // fall / unstick
    if (w.inb(x, y + 1) && w.mat[(y + 1) * W + x] == M::AIR) c.y = y + 1;
    return false;
}

// Spiders hunt on the surface; centipedes and raiders also invade the nest.
void Creatures::hunter(Creature& c, bool invades) {
    const World& w = *sim.world;
    const CreatureDef& d = creatureDef(c.type);
    Colony* col = sim.colony.get();
    Rng& rng = sim.rand;
    const int i = ix(c.y) * w.W + ix(c.x);
    if (w.mat[i] == M::WATER) {
        c.hp -= 0.05;
        if (i - w.W >= 0 && MP.solid[w.mat[i - w.W]] == 0) c.y--;
    }
    if (MP.solid[w.mat[i]]) { c.y = std::max(0.0, c.y - 1); return; }
    if (!navWalkable(w, i) && w.inb(ix(c.x), ix(c.y) + 1) && !MP.solid[w.mat[i + w.W]]) { c.y++; return; }
    if (c.cd > 0) c.cd--;
    antsBite(c);
    c.threat = nearNest(c, invades ? 90 : 60) || w.bg[i] == 1;
    const bool hurt = c.hp < c.maxHp * (c.type == CreatureType::Raider ? 0.5 : 0.35);
    if ((c.ate >= c.appetite || hurt || c.age > DAY_TICKS * 0.7) && c.state != CState::Leave) {
        c.state = CState::Leave;
        if (c.type != CreatureType::Raider) {
            std::string txt = "The " + lower(d.name) + " is leaving";
            if (c.ate) txt += " after catching " + std::to_string(c.ate) + " ant" + (c.ate > 1 ? "s" : "");
            StoryOpts o;
            o.icon = c.type == CreatureType::Spider ? "spider" : "centipede"; o.x = c.x; o.y = c.y;
            storyEvent(sim, txt + ".", o);
        }
    }
    biteAnt(c, d);
    if (c.ignoreT > 0) c.ignoreT--;
    if (c.lurk > 0) {
        c.lurk--;
        if (c.lurk > 0 && !preyNear(c, invades, 10)) return;
        c.lurk = 0;
    }
    c.acc += d.speed * (c.state == CState::Chase ? 1.25 : 1);
    if (c.acc < 1) return;
    c.acc -= 1;
    const bool inside = w.bg[i] == 1;
    if (c.state == CState::Leave) {
        // out of the nest first, then along the surface to the nearest edge of the world
        if (inside) { if (!stepNav(c, F::OUT)) surfaceWalk(c, c.x + c.dir * 5); }
        else if (!stepNav(c, c.x < w.W / 2.0 ? F::EDGE_L : F::EDGE_R)) surfaceWalk(c, c.x < w.W / 2.0 ? -5 : w.W + 5);
        if (c.x <= 3 || c.x >= w.W - 4) {
            c.alive = false;
            if (c.carry && col) {
                col->stats.causes["brood stolen"]++;
                if (Brood* b = col->broodById(c.carry)) b->alive = false;   // carried off the map: gone for good
            }
        }
        return;
    }
    // raiders grab brood and run
    if (c.type == CreatureType::Raider && col) {
        if (c.carry) { c.state = CState::Leave; return; }
        if (Brood* b = col->broodNear(c.x, c.y, 2)) {
            col->unplaceBrood(*b);
            b->carried = true;
            c.carry = b->id;
            c.state = CState::Leave;
            StoryOpts o;
            o.kind = StoryKind::Bad; o.x = c.x; o.y = c.y; o.icon = "swords";
            storyEvent(sim, "A raider snatched a piece of brood!", o);
            return;
        }
    }
    // chase ants it can see on the surface (giving up on ones it can't reach)
    const Ant* prey = preyNear(c, invades && inside ? false : true, 16);
    if (prey) {
        if (c.preyId != prey->id) { c.preyId = prey->id; c.chaseBest = 1e9; c.chaseSteps = 0; }
        c.state = CState::Chase;
        chaseStep(c, prey->x, prey->y, invades);
        const double dd = std::fabs(prey->x - c.x) + std::fabs(prey->y - c.y);
        if (dd < c.chaseBest - 0.5) { c.chaseBest = dd; c.chaseSteps = 0; }
        else if (++c.chaseSteps > 25) { c.ignoreId = prey->id; c.ignoreT = 400; c.preyId = 0; }
        return;
    }
    c.state = CState::Approach;
    if (invades && col) {
        // the brood field leads from the surface, in through an entrance, to the nursery
        if (stepNav(c, F::BROOD) || stepNav(c, F::QUEEN)) return;
        if (const Entrance* e = nearestEntrance(c)) { travel(c, e->x); return; }
    }
    // patrol around the nest, pausing to lie in ambush now and then
    const Entrance* e = nearestEntrance(c);
    if (!c.goal || std::fabs(*c.goal - c.x) <= 3) {
        if (c.goal && rng.chance(0.5)) c.lurk = rng.irange(120, 500);
        const double around = rng.range(-60, 60);
        c.goal = int(js::clamp(js::round((e ? e->x : w.W / 2.0) + around), 6, w.W - 7));
    }
    travel(c, *c.goal);
}

// nearest visible ant on the surface (skipping one it recently gave up on)
const Ant* Creatures::preyNear(const Creature& c, bool surfaceOnly, double range) const {
    const Colony* col = sim.colony.get();
    const World& w = *sim.world;
    if (!col) return nullptr;
    const Ant* prey = nullptr;
    double pd = range;
    for (const auto& ap : col->ants) {
        const Ant& a = *ap;
        if (!a.alive || (c.ignoreT > 0 && a.id == c.ignoreId)) continue;
        if (surfaceOnly && w.bg[a.y * w.W + a.x] != 0) continue;
        const double dd = std::fabs(a.x - c.x) + std::fabs(a.y - c.y);
        if (dd < pd) { pd = dd; prey = &a; }
    }
    return prey;
}

// long walks use the edge flow fields; the last few cells are greedy
bool Creatures::travel(Creature& c, double tx) {
    if (std::fabs(c.x - tx) <= 3) return surfaceWalk(c, tx);
    return stepNav(c, tx < c.x ? F::EDGE_L : F::EDGE_R) || surfaceWalk(c, tx);
}

// greedy step toward a point; surface hunters won't follow prey down into the nest
bool Creatures::chaseStep(Creature& c, double tx, double ty, bool mayEnter) {
    const World& w = *sim.world;
    const int W = w.W;
    const int x = ix(c.x), y = ix(c.y);
    int pick = -1;
    double best = js::hypot(tx - x, ty - y) + 0.4;
    for (int k = 0; k < 8; k++) {
        const int nx = x + NAV_DX[k], ny = y + NAV_DY[k];
        if (!w.inb(nx, ny)) continue;
        const int j = ny * W + nx;
        if (!navWalkable(w, j) || (!mayEnter && w.bg[j] == 1)) continue;
        const double s = js::hypot(tx - nx, ty - ny) + sim.rand.next() * 0.3;
        if (s < best) { best = s; pick = j; }
    }
    if (pick < 0) return false;
    pushTrail(c, x, y);
    const int nx = pick % W;
    if (nx != x) c.dir = nx > x ? 1 : -1;
    c.x = nx; c.y = pick / W; c.frame ^= 1;
    return true;
}

const Entrance* Creatures::nearestEntrance(const Creature& c) const {
    const Entrance* best = nullptr;
    double bd = 1e9;
    for (const Entrance& e : sim.nest->entrances) {
        const double d = std::fabs(e.x - c.x);
        if (d < bd) { bd = d; best = &e; }
    }
    return best;
}

void Creatures::mole(Creature& c) {
    World& w = *sim.world;
    const int W = w.W;
    Colony* col = sim.colony.get();
    Rng& rng = sim.rand;
    c.threat = false;
    c.acc += creatureDef(CreatureType::Mole).speed * (c.hp < c.maxHp * 0.5 ? 1.6 : 1);
    if (c.cd > 0) c.cd--;
    antsBite(c);
    if (c.hp < c.maxHp * 0.5 && c.state != CState::Leave) {
        c.state = CState::Leave;
        c.dir = -c.dir;
        StoryOpts o;
        o.kind = StoryKind::Good; o.icon = "mole"; o.x = c.x; o.y = c.y; o.major = true;
        storyEvent(sim, "The ants drove the mole away!", o);
    }
    if (c.acc < 1) return;
    c.acc -= 1;
    // gently wavy path, steering around rocks
    const double nx = c.fx + c.dir;
    double ny = c.fy + std::sin((c.fx + c.wob * 30) * 0.05) * 0.35;
    const int ahead = int(js::round(ny)) * W + int(js::round(nx + c.dir * 5));
    if (w.mat[ahead] == M::ROCK || w.mat[ahead] == M::BEDROCK) ny += (w.mat[ahead - W * 6] == M::ROCK ? 1 : -1) * 1.2;
    const double minY = w.surf[size_t(js::clamp(js::round(nx), 0, W - 1))] + 9;
    ny = js::clamp(ny, minY, w.H - 30);
    c.fx = nx; c.fy = ny; c.x = js::round(nx); c.y = js::round(ny);
    c.frame ^= 1;
    const int R = 4;
    const int cx = int(c.x), cy = int(c.y);
    for (int dy = -R; dy <= R; dy++) {
        for (int dx = -R - 1; dx <= R + 1; dx++) {
            if ((dx * dx) / 1.4 + dy * dy > R * R) continue;
            const int x = cx + dx, y = cy + dy;
            if (!w.inb(x, y)) continue;
            const int i = y * W + x;
            const uint8_t m = w.mat[i];
            if (MP.soil[m] || m == M::LOOSE || m == M::FOOD || m == M::CORPSE || m == M::WASTE || m == M::ROOT) w.set(i, M::AIR, 0);
        }
    }
    // molehill: push soil up to the surface now and then
    if (rng.chance(0.03)) {
        const int x = cx, top = w.groundAir(int(js::clamp(x, 0, W - 1)));
        for (int k = 0; k < 14; k++) {
            const int xx = x + rng.irange(-3, 3);
            const int yy = top - rng.irange(0, 2);
            if (w.inb(xx, yy) && w.mat[yy * W + xx] == M::AIR) w.set(yy * W + xx, M::LOOSE, M::TOPSOIL);
        }
    }
    // eat what it bumps into
    if (col) {
        for (size_t k = 0; k < col->ants.size(); k++) {
            Ant& a = *col->ants[k];
            if (a.alive && std::abs(a.x - cx) <= R + 1 && std::abs(a.y - cy) <= R && rng.chance(0.25)) col->kill(a, "eaten by a mole");
        }
        for (auto& bp : col->brood) {
            Brood& b = *bp;
            if (b.alive && !b.carried && std::abs(b.x - cx) <= R + 1 && std::abs(b.y - cy) <= R) {
                b.alive = false;
                col->unplaceBrood(b);
                col->stats.causes["brood: eaten by a mole"]++;
            }
        }
        c.threat = w.inb(cx, cy) && w.bg[cy * W + cx] == 1 && nearNest(c, 120);
    }
    if (c.x < -6 || c.x > W + 6) c.alive = false;
}

void Creatures::bird(Creature& c) {
    const World& w = *sim.world;
    Colony* col = sim.colony.get();
    c.frame = int((sim.time.tick >> 3) & 1);
    if (c.state == CState::Approach) {
        c.fx += c.dir * 0.9;
        // spot an ant on the surface below
        if (col && c.ate < c.appetite && sim.rand.chance(0.04)) {
            for (const auto& ap : col->ants) {
                const Ant& a = *ap;
                if (a.alive && w.bg[a.y * w.W + a.x] == 0 && std::fabs(a.x - c.fx) < 30 && a.caste != Caste::Queen) {
                    c.state = CState::Dive;
                    c.target = a.id;
                    break;
                }
            }
        }
    } else if (c.state == CState::Dive) {
        Ant* a = col ? col->antById(c.target) : nullptr;
        if (!a || !a->alive || w.bg[a->y * w.W + a->x] != 0) {
            c.state = CState::Climb;
        } else {
            const double dx = a->x - c.fx, dy = a->y - 3 - c.fy;
            double dd = js::hypot(dx, dy);
            if (dd == 0) dd = 1;
            c.fx += dx / dd * 1.4;
            c.fy += dy / dd * 1.4;
            if (dd < 2.5) { col->kill(*a, "eaten by a bird"); c.ate++; c.state = CState::Climb; }
        }
    } else if (c.state == CState::Climb) {
        c.fx += c.dir * 0.9;
        c.fy -= 0.7;
        if (c.fy < 30) c.state = c.ate < c.appetite ? CState::Approach : CState::Leave;
    } else {
        c.fx += c.dir * 1.1;
        c.fy -= 0.15;
    }
    c.x = c.fx; c.y = c.fy;
    if (c.fx < -20 || c.fx > w.W + 20 || c.fy < -10) c.alive = false;
}

void Creatures::worm(Creature& c) {
    const World& w = *sim.world;
    const int W = w.W;
    c.acc += creatureDef(CreatureType::Worm).speed;
    const int i = ix(c.y) * W + ix(c.x);
    if (!MP.solid[w.mat[i + W]] && w.mat[i + W] != M::WATER && c.y < w.H - 1) { c.y++; return; }
    // dries out in the sun after the rain has gone
    if (sim.weather->rain < 0.05 && w.bg[i] == 0) c.hp -= sim.time.daylight() * 0.01 + 0.002;
    antsBite(c);
    if (c.acc < 1) return;
    c.acc -= 1;
    if (sim.rand.chance(0.05)) c.dir = -c.dir;
    surfaceWalk(c, c.x + c.dir * 4);
}

} // namespace ant
