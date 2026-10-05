// Native saves (version 2): every piece of simulation state, so a loaded game continues exactly
// like the saved one. Small state goes into the JSON part, the cell grids into the binary tail.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <type_traits>

#include "io/Save.h"
#include "io/SaveCodec.h"
#include "io/SaveContainer.h"
#include "core/JsMath.h"
#include "sim/Colony.h"
#include "sim/Creatures.h"
#include "sim/Data.h"
#include "sim/Events.h"
#include "sim/Nav.h"
#include "sim/Nest.h"
#include "sim/Physics.h"
#include "sim/Plants.h"
#include "sim/Sim.h"
#include "sim/Story.h"
#include "sim/Weather.h"
#include "sim/World.h"

namespace ant::io {

// ---- lenient readers -----------------------------------------------------------------------------

namespace {
const J kNull;
}

double num(const J& j, double def) {
    if (j.is_number()) return j.get<double>();
    if (j.is_boolean()) return j.get<bool>() ? 1 : 0;
    return def;
}
int inum(const J& j, int def) {
    if (j.is_number_integer()) return int(j.get<int64_t>());
    if (j.is_number()) {
        const double d = j.get<double>();
        return std::isfinite(d) ? int(std::trunc(d)) : def;
    }
    if (j.is_boolean()) return j.get<bool>() ? 1 : 0;
    return def;
}
bool flag(const J& j, bool def) {
    if (j.is_boolean()) return j.get<bool>();
    if (j.is_number()) return j.get<double>() != 0;
    if (j.is_string()) return !j.get<std::string>().empty();
    return def;
}
std::string str(const J& j, const std::string& def) { return j.is_string() ? j.get<std::string>() : def; }
const J& at(const J& obj, const char* key) {
    if (!obj.is_object()) return kNull;
    const auto it = obj.find(key);
    return it == obj.end() ? kNull : *it;
}

int64_t i64(const J& j, int64_t def) {
    if (j.is_number_integer()) return j.get<int64_t>();
    if (j.is_number()) return int64_t(std::trunc(j.get<double>()));
    return def;
}
std::vector<int> ints(const J& j) {
    std::vector<int> v;
    if (j.is_array()) { v.reserve(j.size()); for (const J& e : j) v.push_back(inum(e)); }
    return v;
}
std::array<uint32_t, 4> state4(const J& j) {
    std::array<uint32_t, 4> s{1, 2, 3, 4};
    if (j.is_array() && j.size() == 4)
        for (size_t k = 0; k < 4; k++) s[k] = uint32_t(int64_t(std::llround(num(j[k]))));   // web: may be negative int32
    return s;
}
Path pathFromJ(const J& j) {
    Path p;
    if (j.is_array()) for (const J& e : j) p.push_back({num(e[0]), num(e[1])});
    return p;
}
namespace {

J pathJ(const Path& p) {
    J a = J::array();
    for (const Pt& q : p) a.push_back({q[0], q[1]});
    return a;
}

const char* antStateKey(AntState s) { return s == AntState::Feed ? "feed" : s == AntState::Fly ? "fly" : ""; }
AntState antStateFrom(const std::string& s) { return s == "feed" ? AntState::Feed : s == "fly" ? AntState::Fly : AntState::None; }
CState cstateFrom(const std::string& s) {
    for (int k = 0; k < 5; k++) if (s == cstateKey(CState(k))) return CState(k);
    return CState::Approach;
}
StoryKind storyKindFrom(const std::string& s) {
    for (int k = 0; k < 4; k++) if (s == storyKindKey(StoryKind(k))) return StoryKind(k);
    return StoryKind::Info;
}

} // namespace

// ---- field tables (shared with the web importer: same names as the JavaScript objects) -----------

#define ANT_NUM(k) AntField{#k, [](const Ant& a) -> J { return a.k; }, [](Ant& a, const J& j) { a.k = static_cast<std::remove_reference_t<decltype(a.k)>>(num(j, double(a.k))); }}
#define ANT_BOOL(k) AntField{#k, [](const Ant& a) -> J { return a.k; }, [](Ant& a, const J& j) { a.k = flag(j, a.k); }}
#define CR_NUM(k) CreatureField{#k, [](const Creature& c) -> J { return c.k; }, [](Creature& c, const J& j) { c.k = static_cast<std::remove_reference_t<decltype(c.k)>>(num(j, double(c.k))); }}
#define CR_BOOL(k) CreatureField{#k, [](const Creature& c) -> J { return c.k; }, [](Creature& c, const J& j) { c.k = flag(j, c.k); }}

const std::vector<AntField>& antFields() {
    static const std::vector<AntField> F = {
        ANT_NUM(id),
        AntField{"caste", [](const Ant& a) -> J { return casteKey(a.caste); }, [](Ant& a, const J& j) { a.caste = casteFromKey(str(j)).value_or(Caste::Worker); }},
        ANT_NUM(x), ANT_NUM(y), ANT_NUM(hx), ANT_NUM(hy), ANT_NUM(dir), ANT_NUM(age), ANT_NUM(life), ANT_NUM(maxHp), ANT_NUM(hp), ANT_NUM(speed),
        AntField{"task", [](const Ant& a) -> J { return taskKey(a.task); }, [](Ant& a, const J& j) { a.task = taskFromKey(str(j)).value_or(Task::Rest); }},
        AntField{"state", [](const Ant& a) -> J { return antStateKey(a.state); }, [](Ant& a, const J& j) { a.state = antStateFrom(str(j)); }},
        ANT_NUM(carry), ANT_NUM(carryMat), ANT_NUM(carrySub), ANT_NUM(carryMoist), ANT_NUM(carryRef),
        ANT_NUM(moveAcc), ANT_NUM(timer), ANT_NUM(digT), ANT_NUM(drown), ANT_NUM(buried), ANT_NUM(memX), ANT_NUM(memY), ANT_NUM(trail),
        ANT_NUM(wdir), ANT_NUM(frame), ANT_NUM(callow), ANT_BOOL(alive), ANT_NUM(outT), ANT_NUM(dumpX), ANT_NUM(target), ANT_NUM(stuck),
        ANT_BOOL(canStep), ANT_NUM(fx), ANT_NUM(fy), ANT_NUM(portions), ANT_NUM(badT), ANT_NUM(tBest), ANT_NUM(tSteps), ANT_NUM(lost),
        ANT_NUM(dropWalk), ANT_NUM(idleT), ANT_NUM(trailDir), ANT_NUM(reserve),
    };
    return F;
}

const std::vector<CreatureField>& creatureFields() {
    static const std::vector<CreatureField> F = {
        CR_NUM(id),
        CreatureField{"type", [](const Creature& c) -> J { return creatureDef(c.type).key; }, [](Creature& c, const J& j) { c.type = creatureFromKey(str(j)).value_or(CreatureType::Spider); }},
        CR_NUM(x), CR_NUM(y), CR_NUM(fx), CR_NUM(fy), CR_NUM(hp), CR_NUM(maxHp), CR_BOOL(alive), CR_NUM(dir), CR_NUM(acc), CR_NUM(cd), CR_NUM(ate),
        CR_NUM(appetite), CR_NUM(age),
        CreatureField{"state", [](const Creature& c) -> J { return cstateKey(c.state); }, [](Creature& c, const J& j) { c.state = cstateFrom(str(j)); }},
        CreatureField{"trail", [](const Creature& c) -> J { J a = J::array(); for (const auto& p : c.trail) a.push_back({p[0], p[1]}); return a; },
                      [](Creature& c, const J& j) {
                          c.trail.clear();
                          if (j.is_array()) for (const J& e : j) if (e.is_array() && e.size() >= 2) c.trail.push_back({inum(e[0]), inum(e[1])});
                      }},
        CR_NUM(frame), CR_BOOL(threat), CR_NUM(target), CR_NUM(carry), CR_NUM(antDmg), CR_NUM(preyId), CR_NUM(chaseBest), CR_NUM(chaseSteps),
        CR_NUM(ignoreId), CR_NUM(ignoreT), CR_NUM(lurk),
        CreatureField{"goal", [](const Creature& c) -> J { return c.goal ? J(*c.goal) : J(); },
                      [](Creature& c, const J& j) { c.goal = j.is_number() ? std::optional<int>(inum(j)) : std::nullopt; }},
        CR_NUM(wob),
    };
    return F;
}

const AntField* antField(const std::string& key) {
    for (const auto& f : antFields()) if (key == f.key) return &f;
    return nullptr;
}

J creatureToJ(const Creature& c) {
    J o = J::object();
    for (const auto& f : creatureFields()) o[f.key] = f.get(c);
    return o;
}
void creatureFromJ(Creature& c, const J& o) {
    for (const auto& f : creatureFields()) {
        const J& v = at(o, f.key);
        if (!v.is_null() || std::strcmp(f.key, "goal") == 0) f.set(c, v);
    }
}

J chronicleToJ(const ChronicleEntry& e) {
    J o = {{"day", e.day}, {"clock", e.clock}, {"text", e.text}, {"kind", storyKindKey(e.kind)}, {"icon", e.icon}};
    if (e.x) o["x"] = *e.x;
    if (e.y) o["y"] = *e.y;
    o["major"] = e.major;
    return o;
}
ChronicleEntry chronicleFromJ(const J& o) {
    ChronicleEntry e;
    e.day = inum(at(o, "day"));
    e.clock = str(at(o, "clock"));
    e.text = str(at(o, "text"));
    e.kind = storyKindFrom(str(at(o, "kind"), "info"));
    e.icon = str(at(o, "icon"), "dot");
    if (at(o, "x").is_number()) e.x = inum(at(o, "x"));
    if (at(o, "y").is_number()) e.y = inum(at(o, "y"));
    e.major = flag(at(o, "major"));
    return e;
}

J plantToJ(const Plant& p) {
    J o = {{"id", p.id}, {"kind", plantKindName(p.kind)}, {"x", p.x}, {"y", p.y}, {"seed", p.seed}, {"size", p.size}, {"age", p.age}, {"alive", p.alive}, {"foodAcc", p.foodAcc}};
    if (!p.tree.empty()) o["tree"] = p.tree;
    if (!p.flower.empty()) o["flower"] = p.flower;
    return o;
}
Plant plantFromJ(const J& o) {
    Plant p;
    p.id = inum(at(o, "id"));
    p.kind = plantKindFromName(str(at(o, "kind")));
    p.x = inum(at(o, "x"));
    p.y = inum(at(o, "y"));
    p.seed = uint32_t(int64_t(std::llround(num(at(o, "seed")))));
    p.size = num(at(o, "size"), 1);
    p.age = num(at(o, "age"));
    p.alive = flag(at(o, "alive"), true);
    p.foodAcc = num(at(o, "foodAcc"));
    p.tree = str(at(o, "tree"));
    p.flower = str(at(o, "flower"));
    return p;
}

J cloudsToJ(const std::vector<Cloud>& cs) {
    J a = J::array();
    for (const Cloud& c : cs) a.push_back({{"x", c.x}, {"y", c.y}, {"sprite", c.sprite}, {"scale", c.scale}, {"speed", c.speed}});
    return a;
}
std::vector<Cloud> cloudsFromJ(const J& a) {
    std::vector<Cloud> v;
    if (a.is_array())
        for (const J& o : a) v.push_back({num(at(o, "x")), num(at(o, "y")), inum(at(o, "sprite")), num(at(o, "scale"), 1), num(at(o, "speed"), 1)});
    return v;
}

J chamberToJ(const Chamber& c) {
    return {{"id", c.id}, {"type", chamberInfo(c.type).key}, {"cx", c.cx}, {"cy", c.cy}, {"rx", c.rx}, {"ry", c.ry}, {"player", c.player},
            {"cells", c.cells}, {"floorY", c.floorY}, {"food", c.food}, {"cap", c.cap}};
}
std::unique_ptr<Chamber> chamberFromJ(const J& o) {
    auto c = std::make_unique<Chamber>();
    c->id = inum(at(o, "id"));
    c->type = chamberTypeFromKey(str(at(o, "type"))).value_or(ChamberType::Rest);
    c->cx = inum(at(o, "cx")); c->cy = inum(at(o, "cy")); c->rx = inum(at(o, "rx")); c->ry = inum(at(o, "ry"));
    c->player = flag(at(o, "player"));
    c->cells = ints(at(o, "cells"));
    // (the web save leaves these out: derived like its restore() does)
    c->floorY = at(o, "floorY").is_number() ? inum(at(o, "floorY")) : int(std::floor(c->cy + c->ry * 0.55));
    c->food = inum(at(o, "food"));
    c->cap = at(o, "cap").is_number() ? inum(at(o, "cap")) : int(js::round(c->cells.size() * 0.55));
    return c;
}

std::vector<Entrance> entrancesFromJ(const J& a) {
    std::vector<Entrance> v;
    if (a.is_array())
        for (const J& o : a) {
            Entrance e;
            e.x = inum(at(o, "x")); e.y = inum(at(o, "y")); e.id = inum(at(o, "id"));
            e.plug = ints(at(o, "plug"));
            v.push_back(std::move(e));
        }
    return v;
}

// ---- version 2: write ------------------------------------------------------------------------------

J SaveCodec::writeMeta(const Sim& sim) {
    const World& w = *sim.world;
    J m;
    m["v"] = 2;
    m["app"] = "AntColony native";
    m["seed"] = sim.seed;
    m["biome"] = sim.biomeKey;
    m["species"] = sim.speciesKey;
    m["W"] = w.W;
    m["H"] = w.H;
    m["startDay"] = sim.startDay;
    m["tick"] = sim.time.tick;
    m["rand"] = sim.rand.state();
    m["fast"] = sim.fast.state();
    m["chronicleReady"] = sim.chronicleReady;
    m["speedCap"] = sim.speedCap;
    m["world"] = {{"waterTable", w.waterTable}, {"surfBase", w.surfBase}, {"minSurf", w.minSurf}, {"surfaceRocks", w.surfaceRocks}, {"version", w.version}};

    {
        J list = J::array();
        for (const Plant& p : sim.plants->list) list.push_back(plantToJ(p));
        m["plants"] = std::move(list);
        m["plantsNext"] = sim.plants->nextId;
        m["plantsMild"] = sim.plants->mildWinter;
    }
    {
        const Weather& we = *sim.weather;
        J o = {{"state", weatherDef(we.state).key}, {"timeLeft", we.timeLeft}, {"next", weatherDef(we.next).key}, {"warned", we.warned},
               {"cloud", we.cloud}, {"rain", we.rain}, {"wind", we.wind}, {"windDir", we.windDir}, {"fog", we.fog},
               {"tempOffset", we.tempOffset}, {"tempNoise", we.tempNoise}, {"temp", we.temp}, {"precipSnow", we.precipSnow},
               {"droughtDays", we.droughtDays}, {"rainCarry", we.rainCarry}, {"stormCount", we.stormCount}, {"warnLead", we.warnLead}};
        o["clouds"] = cloudsToJ(we.clouds);
        if (we.lightning) {
            J path = J::array();
            for (const auto& p : we.lightning->path) path.push_back({p[0], p[1]});
            o["lightning"] = {{"x", we.lightning->x}, {"y", we.lightning->y}, {"t", we.lightning->t}, {"path", std::move(path)}};
        } else {
            o["lightning"] = nullptr;
        }
        m["weather"] = std::move(o);
    }
    {
        const Physics& p = *sim.physics;
        m["physics"] = {{"tickN", p.tickN}, {"collapses", p.collapses}, {"recentCollapses", p.recentCollapses}, {"collapseMul", p.collapseMul},
                        {"seasonalWT", p.seasonalWT}, {"evapWater", p.evapWater_}};
    }
    if (const Events* ev = sim.events.get()) {
        m["events"] = {{"mastDays", ev->mastDays}, {"droughtDays", ev->droughtDays}, {"tempShift", ev->tempShift}, {"shiftTarget", ev->shiftTarget},
                       {"shiftDays", ev->shiftDays}, {"enabled", ev->enabled}, {"lastHour", ev->lastHour}, {"recentRain", ev->recentRain},
                       {"wormCooldown", ev->wormCooldown}, {"preyAcc", ev->preyAcc}};
    }
    {
        const Nest& n = *sim.nest;
        J chambers = J::array();
        for (const auto& c : n.chambers) chambers.push_back(chamberToJ(*c));
        J ents = J::array();
        for (const Entrance& e : n.entrances) ents.push_back({{"x", e.x}, {"y", e.y}, {"id", e.id}, {"plug", e.plug}});
        m["nest"] = {{"chambers", std::move(chambers)}, {"entrances", std::move(ents)}, {"tunnelPts", pathJ(n.tunnelPts)},
                     {"nextId", n.nextId}, {"autoPlan", n.autoPlan}, {"plugged", n.plugged}, {"lastExpand", n.lastExpand},
                     {"planned", n.planned}, {"frontier", n.frontier}, {"workCells", n.workCells}, {"pct", n.pct},
                     {"totalPlan", n.totalPlan}, {"dug", n.dug}, {"maxDepth", n.maxDepth}, {"queenChamberId", n.queenChamberId}};
    }
    if (const Nav* nav = sim.nav.get()) m["nav"] = {{"k", nav->k_}, {"tickCount", nav->tickCount_}};
    if (const Colony* col = sim.colony.get()) {
        J keys = J::array();
        for (const auto& f : antFields()) keys.push_back(f.key);
        J ants = J::array();
        for (const auto& a : col->ants) {
            J row = J::array();
            for (const auto& f : antFields()) row.push_back(f.get(*a));
            ants.push_back(std::move(row));
        }
        J brood = J::array();
        for (const auto& b : col->brood)
            brood.push_back({b->id, b->stage, casteKey(b->caste), b->x, b->y, b->age, b->meals, b->wet, b->alive, b->carried, b->misplaced, b->hungry, b->cell});
        J ups = J::array();
        for (const auto& u : upgradeDefs()) if (col->has(u.id)) ups.push_back(u.key);
        J spots = J::array();
        for (const FoodSpot& s : col->foodSpots) spots.push_back({{"x", s.x}, {"y", s.y}, {"s", s.s}});
        J hist = J::array();
        for (const DayRecord& d : col->history) hist.push_back({{"day", d.day}, {"ants", d.ants}, {"brood", d.brood}, {"food", d.food}, {"nest", d.nest}});
        J causes = J::object();
        for (const auto& [k, v] : col->stats.causes) causes[k] = v;
        J broodAt = J::array();
        {
            std::vector<std::pair<int, int>> cells;   // (cell, brood id), sorted: the map has no stable order
            for (const auto& [cell, b] : col->broodAt_) cells.push_back({cell, b->id});
            std::sort(cells.begin(), cells.end());
            for (const auto& [cell, id] : cells) broodAt.push_back({cell, id});
        }
        m["colony"] = {
            {"antKeys", std::move(keys)}, {"ants", std::move(ants)}, {"brood", std::move(brood)},
            {"queenId", col->queen ? col->queen->id : 0}, {"nextId", col->nextId}, {"upgrades", std::move(ups)},
            {"priority", {{"forage", col->priority.forage}, {"dig", col->priority.dig}, {"nurse", col->priority.nurse}}},
            {"soldierRatio", col->soldierRatio},
            {"stats", {{"born", col->stats.born}, {"died", col->stats.died}, {"causes", std::move(causes)}, {"foodIn", col->stats.foodIn},
                       {"peak", col->stats.peak}, {"alatesFlown", col->stats.alatesFlown}, {"flights", col->stats.flights}}},
            {"history", std::move(hist)}, {"foodSpots", std::move(spots)}, {"flightYear", col->flightYear}, {"dead", col->dead},
            {"foodDebt", col->foodDebt}, {"eggAcc", col->eggAcc}, {"honeyAcc", col->honeyAcc}, {"foodUnits", col->foodUnits},
            {"foodCells", col->foodCells}, {"trashWork", col->trashWork}, {"trashCount", col->trashCount}, {"pickupWork", col->pickupWork},
            {"hungryLarvae", col->hungryLarvae}, {"starving", col->starving}, {"flightActive", col->flightActive}, {"canForage", col->canForage},
            {"taskCounts", col->taskCounts}, {"lastDay", col->lastDay}, {"plugTimer", col->plugTimer}, {"broodAt", std::move(broodAt)},
        };
    }
    if (const Creatures* cr = sim.creatures.get()) {
        J list = J::array();
        for (const Creature& c : cr->list) list.push_back(creatureToJ(c));
        m["creatures"] = std::move(list);
        m["creaturesState"] = {{"nextId", cr->nextId}, {"raidActive", cr->raidActive}, {"raidKilled", cr->raidKilled}};
    }
    if (const StoryKeeper* sk = sim.storyKeeper.get()) {
        J deaths = J::array();
        for (const auto& [k, g] : sk->deaths_) deaths.push_back(J::array({J(k), J{{"n", g.n}, {"x", g.x}, {"y", g.y}, {"who", g.who}}}));
        J flood = J::array(), cave = J::array();
        for (const auto& [k, v] : sk->lastFlood_) flood.push_back({k, v});
        for (const auto& [k, v] : sk->lastCave_) cave.push_back({k, v});
        m["story"] = {{"eggs", sk->eggs}, {"eggMile", sk->eggMile}, {"popMile", sk->popMile}, {"firsts", sk->firsts},
                      {"done", sk->chamberDone}, {"planned", sk->chamberPlanned}, {"deaths", std::move(deaths)}, {"flushAt", sk->flushAt_},
                      {"lastFlood", std::move(flood)}, {"lastCave", std::move(cave)}, {"starvingTold", sk->starvingTold_}};
    }
    J chron = J::array();
    for (const ChronicleEntry& e : sim.chronicle) chron.push_back(chronicleToJ(e));
    m["chronicle"] = std::move(chron);
    return m;
}

namespace {
template <class T>
void put(std::vector<uint8_t>& out, const T* p, size_t count) {
    const auto* b = reinterpret_cast<const uint8_t*>(p);
    out.insert(out.end(), b, b + count * sizeof(T));
}
template <class T>
void get(const std::vector<uint8_t>& in, size_t& o, T* p, size_t count) {
    const size_t n = count * sizeof(T);
    if (o + n > in.size()) throw std::runtime_error("the save file's world data is incomplete");
    std::memcpy(p, in.data() + o, n);
    o += n;
}
} // namespace

// Binary tail: the web layout first (mat, sub, moist, flags, bg, surf), then the native extras.
std::vector<uint8_t> SaveCodec::writeBin(const Sim& sim) {
    const World& w = *sim.world;
    const size_t N = size_t(w.N);
    std::vector<uint8_t> out;
    out.reserve(N * 12 + size_t(w.W) * 2);
    put(out, w.mat.data(), N); put(out, w.sub.data(), N); put(out, w.moist.data(), N); put(out, w.flags.data(), N); put(out, w.bg.data(), N);
    put(out, w.surf.data(), w.surf.size());
    put(out, w.shade.data(), N); put(out, w.stamp.data(), N);
    put(out, sim.nest->chamberMap.data(), N);
    put(out, w.pher.data(), N);
    put(out, w.chunk.data(), w.chunk.size());
    return out;
}

// ---- version 2: read -------------------------------------------------------------------------------

void SaveCodec::readBin(Sim& sim, const std::vector<uint8_t>& bin) {
    World& w = *sim.world;
    const size_t N = size_t(w.N);
    size_t o = 0;
    get(bin, o, w.mat.data(), N); get(bin, o, w.sub.data(), N); get(bin, o, w.moist.data(), N); get(bin, o, w.flags.data(), N); get(bin, o, w.bg.data(), N);
    get(bin, o, w.surf.data(), w.surf.size());
    get(bin, o, w.shade.data(), N); get(bin, o, w.stamp.data(), N);
    get(bin, o, sim.nest->chamberMap.data(), N);
    get(bin, o, w.pher.data(), N);
    get(bin, o, w.chunk.data(), w.chunk.size());
}

void SaveCodec::readMeta(Sim& sim, const J& m) {
    World& w = *sim.world;
    sim.rand.setState(state4(at(m, "rand")));
    sim.fast.setState(state4(at(m, "fast")));
    sim.startDay = inum(at(m, "startDay"));
    sim.time.tick = i64(at(m, "tick"));
    sim.chronicleReady = flag(at(m, "chronicleReady"), true);
    sim.speedCap = inum(at(m, "speedCap"), 64);
    {
        const J& o = at(m, "world");
        w.waterTable = num(at(o, "waterTable"), w.waterTable);
        w.surfBase = num(at(o, "surfBase"), w.surfBase);
        w.minSurf = inum(at(o, "minSurf"), w.minSurf);
        w.surfaceRocks.clear();
        for (const J& r : at(o, "surfaceRocks")) w.surfaceRocks.push_back(num(r));
        w.version = uint64_t(i64(at(o, "version")));
    }
    {
        Plants& p = *sim.plants;
        p.list.clear();
        for (const J& o : at(m, "plants")) p.list.push_back(plantFromJ(o));
        p.nextId = inum(at(m, "plantsNext"), p.nextId);
        p.mildWinter = flag(at(m, "plantsMild"), p.mildWinter);
    }
    {
        Weather& we = *sim.weather;
        const J& o = at(m, "weather");
        we.state = weatherFromKey(str(at(o, "state"))).value_or(WeatherState::Clear);
        we.timeLeft = num(at(o, "timeLeft"));
        we.next = weatherFromKey(str(at(o, "next"))).value_or(WeatherState::Partly);
        we.warned = flag(at(o, "warned"));
        we.cloud = num(at(o, "cloud")); we.rain = num(at(o, "rain")); we.wind = num(at(o, "wind")); we.windDir = inum(at(o, "windDir"), 1);
        we.fog = num(at(o, "fog")); we.tempOffset = num(at(o, "tempOffset")); we.tempNoise = num(at(o, "tempNoise"));
        we.temp = num(at(o, "temp"), we.temp); we.precipSnow = flag(at(o, "precipSnow"));
        we.droughtDays = num(at(o, "droughtDays")); we.rainCarry = num(at(o, "rainCarry")); we.stormCount = inum(at(o, "stormCount"));
        we.warnLead = num(at(o, "warnLead"), we.warnLead);
        we.clouds = cloudsFromJ(at(o, "clouds"));
        we.lightning.reset();
        if (const J& l = at(o, "lightning"); l.is_object()) {
            Lightning L;
            L.x = inum(at(l, "x")); L.y = inum(at(l, "y")); L.t = inum(at(l, "t"));
            for (const J& p : at(l, "path")) L.path.push_back({num(p[0]), num(p[1])});
            we.lightning = std::move(L);
        }
    }
    {
        Physics& p = *sim.physics;
        const J& o = at(m, "physics");
        p.tickN = i64(at(o, "tickN"));
        p.collapses = inum(at(o, "collapses"));
        p.recentCollapses = inum(at(o, "recentCollapses"));
        p.collapseMul = num(at(o, "collapseMul"), 1);
        p.seasonalWT = num(at(o, "seasonalWT"));
        p.evapWater_ = num(at(o, "evapWater"));
    }
    if (Events* ev = sim.events.get()) {
        const J& o = at(m, "events");
        ev->mastDays = num(at(o, "mastDays")); ev->droughtDays = num(at(o, "droughtDays")); ev->tempShift = num(at(o, "tempShift"));
        ev->shiftTarget = num(at(o, "shiftTarget")); ev->shiftDays = num(at(o, "shiftDays")); ev->enabled = flag(at(o, "enabled"), true);
        ev->lastHour = i64(at(o, "lastHour"), -1); ev->recentRain = num(at(o, "recentRain"));
        ev->wormCooldown = num(at(o, "wormCooldown")); ev->preyAcc = num(at(o, "preyAcc"));
    }
    {
        Nest& n = *sim.nest;
        const J& o = at(m, "nest");
        n.chambers.clear();
        for (const J& c : at(o, "chambers")) n.chambers.push_back(chamberFromJ(c));
        n.entrances = entrancesFromJ(at(o, "entrances"));
        n.tunnelPts = pathFromJ(at(o, "tunnelPts"));
        n.nextId = inum(at(o, "nextId"), 1); n.autoPlan = flag(at(o, "autoPlan"), true); n.plugged = flag(at(o, "plugged"));
        n.lastExpand = i64(at(o, "lastExpand"), -1);
        n.planned = ints(at(o, "planned")); n.frontier = ints(at(o, "frontier")); n.workCells = ints(at(o, "workCells"));
        n.pct = num(at(o, "pct")); n.totalPlan = inum(at(o, "totalPlan")); n.dug = inum(at(o, "dug")); n.maxDepth = inum(at(o, "maxDepth"));
        n.queenChamberId = inum(at(o, "queenChamberId"));
    }
    if (Nav* nav = sim.nav.get()) {
        const J& o = at(m, "nav");
        nav->k_ = inum(at(o, "k"));
        nav->tickCount_ = i64(at(o, "tickCount"));
    }
    std::vector<std::pair<int, int>> broodAt;
    if (Colony* col = sim.colony.get()) {
        const J& o = at(m, "colony");
        // ants: rows in the order of the saved key list
        std::vector<const AntField*> cols;
        for (const J& k : at(o, "antKeys")) cols.push_back(antField(str(k)));
        col->ants.clear();
        for (const J& row : at(o, "ants")) {
            auto a = std::make_unique<Ant>();
            for (size_t k = 0; k < cols.size() && k < row.size(); k++) if (cols[k]) cols[k]->set(*a, row[k]);
            col->ants.push_back(std::move(a));
        }
        col->brood.clear();
        for (const J& r : at(o, "brood")) {
            auto b = std::make_unique<Brood>();
            b->id = inum(r[0]); b->stage = uint8_t(inum(r[1])); b->caste = casteFromKey(str(r[2])).value_or(Caste::Worker);
            b->x = inum(r[3]); b->y = inum(r[4]); b->age = num(r[5]); b->meals = inum(r[6]); b->wet = num(r[7]);
            b->alive = flag(r[8]); b->carried = flag(r[9]); b->misplaced = flag(r[10]); b->hungry = flag(r[11]); b->cell = inum(r[12], -1);
            col->brood.push_back(std::move(b));
        }
        for (const J& p : at(o, "broodAt")) broodAt.push_back({inum(p[0]), inum(p[1])});
        const int qid = inum(at(o, "queenId"));
        col->queen = nullptr;
        for (const auto& a : col->ants) if (a->id == qid && qid) col->queen = a.get();
        col->nextId = inum(at(o, "nextId"), 1);
        col->upgrades = 0;
        for (const J& u : at(o, "upgrades")) if (const UpgradeDef* d = upgradeByKey(str(u))) col->upgrades |= 1u << unsigned(d->id);
        const J& pr = at(o, "priority");
        col->priority = {num(at(pr, "forage"), 1), num(at(pr, "dig"), 1), num(at(pr, "nurse"), 1)};
        col->soldierRatio = num(at(o, "soldierRatio"), 0.12);
        const J& st = at(o, "stats");
        col->stats = {};
        col->stats.born = inum(at(st, "born")); col->stats.died = inum(at(st, "died")); col->stats.foodIn = inum(at(st, "foodIn"));
        col->stats.peak = inum(at(st, "peak")); col->stats.alatesFlown = inum(at(st, "alatesFlown")); col->stats.flights = inum(at(st, "flights"));
        if (const J& c = at(st, "causes"); c.is_object()) for (const auto& [k, v] : c.items()) col->stats.causes[k] = inum(v);
        col->history.clear();
        for (const J& d : at(o, "history"))
            col->history.push_back({inum(at(d, "day")), inum(at(d, "ants")), inum(at(d, "brood")), inum(at(d, "food")), inum(at(d, "nest"))});
        col->foodSpots.clear();
        for (const J& s : at(o, "foodSpots")) col->foodSpots.push_back({num(at(s, "x")), num(at(s, "y")), num(at(s, "s"), 1)});
        col->flightYear = inum(at(o, "flightYear"), -1);
        col->dead = flag(at(o, "dead"));
        col->foodDebt = num(at(o, "foodDebt"));
        col->eggAcc = num(at(o, "eggAcc"));
        col->honeyAcc = num(at(o, "honeyAcc"));
        col->foodUnits = inum(at(o, "foodUnits"));
        col->foodCells = ints(at(o, "foodCells"));
        col->trashWork = ints(at(o, "trashWork"));
        col->trashCount = inum(at(o, "trashCount"));
        col->pickupWork = ints(at(o, "pickupWork"));
        col->hungryLarvae = inum(at(o, "hungryLarvae"));
        col->starving = num(at(o, "starving"));
        col->flightActive = flag(at(o, "flightActive"));
        col->canForage = flag(at(o, "canForage"), true);
        const auto tc = ints(at(o, "taskCounts"));
        for (size_t k = 0; k < col->taskCounts.size(); k++) col->taskCounts[k] = k < tc.size() ? tc[k] : 0;
        col->lastDay = inum(at(o, "lastDay"), -1);
        col->plugTimer = num(at(o, "plugTimer"));
    }
    if (Creatures* cr = sim.creatures.get()) {
        cr->list.clear();
        for (const J& o : at(m, "creatures")) {
            Creature c;
            creatureFromJ(c, o);
            cr->list.push_back(std::move(c));
        }
        const J& s = at(m, "creaturesState");
        cr->nextId = inum(at(s, "nextId"), 1);
        cr->raidActive = flag(at(s, "raidActive"));
        cr->raidKilled = inum(at(s, "raidKilled"));
    }
    if (StoryKeeper* sk = sim.storyKeeper.get()) {
        const J& o = at(m, "story");
        sk->eggs = inum(at(o, "eggs")); sk->eggMile = inum(at(o, "eggMile")); sk->popMile = inum(at(o, "popMile"));
        sk->firsts.clear();
        for (const J& f : at(o, "firsts")) sk->firsts.insert(str(f));
        sk->chamberDone.clear(); sk->chamberPlanned.clear();
        for (int id : ints(at(o, "done"))) sk->chamberDone.insert(id);
        for (int id : ints(at(o, "planned"))) sk->chamberPlanned.insert(id);
        sk->deaths_.clear();
        for (const J& d : at(o, "deaths")) {
            StoryKeeper::DeathGroup g;
            const J& gj = d[1];
            g.n = inum(at(gj, "n")); g.x = inum(at(gj, "x")); g.y = inum(at(gj, "y"));
            for (const J& who : at(gj, "who")) g.who.push_back(str(who));
            sk->deaths_.push_back({str(d[0]), std::move(g)});
        }
        sk->flushAt_ = i64(at(o, "flushAt"));
        sk->lastFlood_.clear(); sk->lastCave_.clear();
        for (const J& p : at(o, "lastFlood")) sk->lastFlood_[inum(p[0])] = i64(p[1]);
        for (const J& p : at(o, "lastCave")) sk->lastCave_[inum(p[0])] = i64(p[1]);
        sk->starvingTold_ = flag(at(o, "starvingTold"));
    }
    sim.chronicle.clear();
    for (const J& e : at(m, "chronicle")) sim.chronicle.push_back(chronicleFromJ(e));
    SaveCodec::rebuildColonyIndex(sim, &broodAt);
}

void SaveCodec::rebuildColonyIndex(Sim& sim, const std::vector<std::pair<int, int>>* broodAt) {
    Colony* col = sim.colony.get();
    if (!col) return;
    col->broodById_.clear();
    col->broodAt_.clear();
    for (const auto& b : col->brood) col->broodById_[b->id] = b.get();
    if (broodAt) {
        for (const auto& [cell, id] : *broodAt)
            if (Brood* b = col->broodById(id)) col->broodAt_[cell] = b;
    } else {
        for (const auto& b : col->brood)
            if (b->alive && !b->carried && b->cell >= 0) col->broodAt_[b->cell] = b.get();
    }
    col->alive_ = 0;
    col->workers_ = 0;
    for (const auto& a : col->ants) {
        if (!a->alive) continue;
        col->alive_++;
        if (a->caste == Caste::Worker || a->caste == Caste::Soldier) col->workers_++;
    }
}

// What a load rebuilds instead of storing; snapshot() runs the same steps on the live sim first.
void SaveCodec::finishLoad(Sim& sim) {
    sim.plants->render(sim.time.season());
    if (sim.nav) sim.nav->computeAll();
    sim.outbox.clear();
}

// ---- public API ------------------------------------------------------------------------------------

SaveInfo infoOf(const Sim& sim) {
    SaveInfo i;
    i.day = sim.dayNumber();
    i.ants = sim.colony ? sim.colony->population() : 0;
    i.biome = sim.biome ? sim.biome->name : sim.biomeKey;
    i.species = sim.species ? sim.species->name : sim.speciesKey;
    i.seed = sim.seed;
    i.when = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    return i;
}

std::string infoToJson(const SaveInfo& i) {
    const J o = {{"day", i.day}, {"ants", i.ants}, {"biome", i.biome}, {"species", i.species}, {"seed", i.seed}, {"when", i.when}};
    return o.dump();
}

bool infoFromJson(const std::string& s, SaveInfo& out) {
    const J o = J::parse(s, nullptr, false);
    if (!o.is_object()) return false;
    out.day = inum(at(o, "day"));
    out.ants = inum(at(o, "ants"));
    out.biome = str(at(o, "biome"));
    out.species = str(at(o, "species"));
    out.seed = str(at(o, "seed"));
    out.when = i64(at(o, "when"));
    return true;
}

Snapshot snapshot(Sim& sim) {
    SaveCodec::finishLoad(sim);   // bring the rebuilt caches up to date (the outbox was drained already)
    Snapshot s;
    s.json = SaveCodec::writeMeta(sim).dump();
    s.bin = SaveCodec::writeBin(sim);
    s.info = infoOf(sim);
    return s;
}

std::vector<uint8_t> encode(const Snapshot& s, int level) { return packSave(s.json, s.bin, level); }

LoadResult load(const std::vector<uint8_t>& bytes) {
    const SaveBlob blob = unpackSave(bytes);
    const J m = J::parse(blob.json, nullptr, false);
    if (!m.is_object()) throw std::runtime_error("the save file's header is damaged");
    LoadResult r;
    r.version = inum(at(m, "v"));
    if (r.version != 1 && r.version != 2) throw std::runtime_error("unknown save version " + std::to_string(r.version));
    SimOptions o;
    o.seed = str(at(m, "seed"));
    o.biome = str(at(m, "biome"));
    o.species = str(at(m, "species"));
    o.W = inum(at(m, "W"), 1280);
    o.H = inum(at(m, "H"), 640);
    if (o.seed.empty() || o.W < 64 || o.H < 64 || o.W > 8192 || o.H > 8192) throw std::runtime_error("the save file's world size or seed is invalid");
    if (biomeIndex(o.biome) < 0) throw std::runtime_error("unknown biome '" + o.biome + "' in the save");
    if (speciesIndex(o.species) < 0) throw std::runtime_error("unknown ant species '" + o.species + "' in the save");
    const size_t N = size_t(o.W) * size_t(o.H);
    const size_t need = r.version == 2 ? N * 12 + size_t(o.W) * 2 : N * 5 + size_t(o.W) * 2;
    if (blob.bin.size() < need) throw std::runtime_error("the save file's world data is incomplete");
    o.randState = state4(at(m, "rand"));
    r.sim = std::make_unique<Sim>(o);   // regenerates the world from the seed; the save is laid over it
    if (r.version == 2) {
        SaveCodec::readBin(*r.sim, blob.bin);
        SaveCodec::readMeta(*r.sim, m);
    } else {
        SaveCodec::importWeb(*r.sim, m, blob.bin, r.notes);
    }
    SaveCodec::finishLoad(*r.sim);
    return r;
}

} // namespace ant::io
