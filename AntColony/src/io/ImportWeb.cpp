// Web saves (version 1, from the old browser version): a line-by-line port of save.js restore().
// The Sim was already built from the save's seed, so terrain, plants, shading and soil layers are
// regenerated exactly; everything the web save stored is then laid over that.
#include <cmath>
#include <cstring>
#include <map>
#include <stdexcept>

#include "core/JsMath.h"
#include "io/Save.h"
#include "io/SaveCodec.h"
#include "sim/Colony.h"
#include "sim/Creatures.h"
#include "sim/Data.h"
#include "sim/Events.h"
#include "sim/Materials.h"
#include "sim/Nav.h"
#include "sim/Nest.h"
#include "sim/Physics.h"
#include "sim/Plants.h"
#include "sim/Sim.h"
#include "sim/Story.h"
#include "sim/Weather.h"
#include "sim/World.h"

namespace ant::io {

// The web chronicle stored emoji; the native game draws pixel icons. Every emoji the web version
// could put into a story line is listed (🐛 meant both the caterpillar and the centipede).
std::string iconForEmoji(const std::string& e, const std::string& text) {
    static const std::map<std::string, std::string> M = {
        {"♛", "queen"}, {"⚔", "swords"}, {"⚡", "lightning"}, {"⛏", "pickaxe"}, {"⛰", "rocks"}, {"✦", "granary"}, {"◉", "brood"},
        {"○", "gallery"}, {"✕", "midden"}, {"⬆", "upgrade"}, {"🌰", "acorn"}, {"🍎", "apple"}, {"🍖", "food"}, {"🎉", "party"},
        {"🐣", "hatch"}, {"🦋", "moth"}, {"🦗", "cricket"}, {"🪰", "fly"}, {"🪱", "worm"}, {"🪲", "beetle"}, {"🔥", "fire"},
        {"🕷", "spider"}, {"🦔", "mole"}, {"💧", "drop"}, {"🍂", "leaf"}, {"⌛", "hourglass"}, {"❄", "snowflake"}, {"✝", "grave"},
        {"🌊", "wave"}, {"🌬", "wind"}, {"🏜", "desert"}, {"🚧", "barrier"}, {"🚪", "door"}, {"🪽", "wings"}, {"🛡", "shield"},
        {"•", "dot"}, {"", "dot"},
    };
    // emoji may carry a variation selector (U+FE0F)
    std::string key = e;
    if (const auto p = key.find("\xEF\xB8\x8F"); p != std::string::npos) key.erase(p, 3);
    if (key == "🐛") return text.find("entipede") != std::string::npos ? "centipede" : "caterpillar";
    const auto it = M.find(key);
    return it == M.end() ? std::string() : it->second;
}

void SaveCodec::importWeb(Sim& sim, const J& m, const std::vector<uint8_t>& bin, std::vector<std::string>& notes) {
    World& w = *sim.world;
    const size_t N = size_t(w.N);
    // grids: mat, sub, moist, flags, bg, then the ground line as int16
    size_t o = 0;
    for (auto* g : {&w.mat, &w.sub, &w.moist, &w.flags, &w.bg}) { std::memcpy(g->data(), bin.data() + o, N); o += N; }
    std::memcpy(w.surf.data(), bin.data() + o, w.surf.size() * 2);
    {
        const J& wo = at(m, "world");
        if (!at(wo, "waterTable").is_null()) w.waterTable = num(at(wo, "waterTable"));
        if (!at(wo, "surfBase").is_null()) w.surfBase = num(at(wo, "surfBase"));
        if (!at(wo, "minSurf").is_null()) w.minSurf = inum(at(wo, "minSurf"));
        if (at(wo, "surfaceRocks").is_array()) {
            w.surfaceRocks.clear();
            for (const J& r : at(wo, "surfaceRocks")) w.surfaceRocks.push_back(num(r));
        }
    }
    std::fill(w.chunk.begin(), w.chunk.end(), uint8_t(3));   // wake all of physics
    w.version++;
    sim.startDay = inum(at(m, "startDay"), sim.startDay);
    sim.time.tick = i64(at(m, "tick"), sim.time.tick);

    // plants. A web save with none (the web version could lose them all) keeps the plants regrown
    // from the seed instead, so the world isn't left bare.
    Plants& plants = *sim.plants;
    std::vector<Plant> saved;
    for (const J& p : at(m, "plants")) saved.push_back(plantFromJ(p));
    if (!saved.empty()) {
        plants.list = std::move(saved);
        plants.nextId = inum(at(m, "plantsNext"), plants.nextId);
    } else {
        plants.nextId = std::max(plants.nextId, inum(at(m, "plantsNext"), plants.nextId));
        notes.push_back("the save had no plants; regrew the seed's " + std::to_string(plants.list.size()) + " plants");
    }
    plants.dirty = true;
    plants.drawnSeason = -1;

    // weather (Object.assign of the saved fields)
    {
        Weather& we = *sim.weather;
        const J& wo = at(m, "weather");
        if (auto s = weatherFromKey(str(at(wo, "state")))) we.state = *s;
        we.timeLeft = num(at(wo, "timeLeft"), we.timeLeft);
        if (auto s = weatherFromKey(str(at(wo, "next")))) we.next = *s;
        we.warned = flag(at(wo, "warned"), we.warned);
        we.cloud = num(at(wo, "cloud"), we.cloud);
        we.rain = num(at(wo, "rain"), we.rain);
        we.wind = num(at(wo, "wind"), we.wind);
        we.windDir = inum(at(wo, "windDir"), we.windDir);
        we.fog = num(at(wo, "fog"), we.fog);
        we.tempOffset = num(at(wo, "tempOffset"), we.tempOffset);
        we.tempNoise = num(at(wo, "tempNoise"), we.tempNoise);
        we.droughtDays = num(at(wo, "droughtDays"), we.droughtDays);
        if (at(wo, "clouds").is_array()) we.clouds = cloudsFromJ(at(wo, "clouds"));
        we.stormCount = inum(at(wo, "stormCount"), we.stormCount);
    }
    {
        Physics& p = *sim.physics;
        const J& po = at(m, "physics");
        p.seasonalWT = num(at(po, "seasonalWT"), p.seasonalWT);
        p.collapseMul = num(at(po, "collapseMul"), p.collapseMul);
        p.collapses = inum(at(po, "collapses"), p.collapses);
    }
    if (Events* ev = sim.events.get()) {
        const J& eo = at(m, "events");
        ev->mastDays = num(at(eo, "mastDays"), ev->mastDays);
        ev->droughtDays = num(at(eo, "droughtDays"), ev->droughtDays);
        ev->tempShift = num(at(eo, "tempShift"), ev->tempShift);
        ev->shiftTarget = num(at(eo, "shiftTarget"), ev->shiftTarget);
        ev->shiftDays = num(at(eo, "shiftDays"), ev->shiftDays);
        ev->enabled = flag(at(eo, "enabled"), ev->enabled);
    }

    // nest
    Nest& nest = *sim.nest;
    {
        const J& no = at(m, "nest");
        nest.chamberMap.fill(0);
        nest.chambers.clear();
        for (const J& c : at(no, "chambers")) {
            auto ch = chamberFromJ(c);   // floorY / food / cap derived like the web restore
            ch->food = 0;
            for (int i : ch->cells) if (i >= 0 && i < w.N) nest.chamberMap[i] = uint16_t(ch->id);
            nest.chambers.push_back(std::move(ch));
        }
        nest.queenChamberId = 0;
        for (const auto& c : nest.chambers) if (c->type == ChamberType::Queen) { nest.queenChamberId = c->id; break; }
        nest.entrances = entrancesFromJ(at(no, "entrances"));
        nest.tunnelPts = pathFromJ(at(no, "tunnelPts"));
        nest.nextId = inum(at(no, "nextId"), nest.nextId);
        nest.autoPlan = flag(at(no, "autoPlan"), nest.autoPlan);
        nest.plugged = flag(at(no, "plugged"), nest.plugged);
        nest.lastExpand = i64(at(no, "lastExpand"), nest.lastExpand);
        nest.planned.clear();
        for (int i = 0; i < w.N; i++) if (w.flags[i] & Flag::PLAN) nest.planned.push_back(i);
    }

    // colony
    Colony& col = *sim.colony;
    const J& co = at(m, "colony");
    col.ants.clear();
    col.brood.clear();
    std::map<int, Brood*> broodById;
    for (const J& r : at(co, "brood")) {
        auto b = std::make_unique<Brood>();
        b->id = inum(r[0]);
        b->stage = uint8_t(js::clamp(inum(r[1]), 0, 2));
        b->caste = casteFromKey(str(r[2])).value_or(Caste::Worker);
        b->x = inum(r[3]); b->y = inum(r[4]);
        b->age = num(r[5]); b->meals = inum(r[6]);
        b->wet = 0; b->alive = true; b->carried = flag(r[7]); b->misplaced = false;
        b->cell = inum(r[8], -1);
        broodById[b->id] = b.get();
        col.brood.push_back(std::move(b));
    }
    std::vector<const AntField*> cols;
    for (const J& k : at(co, "antKeys")) {
        const AntField* f = antField(str(k));
        if (!f) notes.push_back("ignored ant field '" + str(k) + "'");
        cols.push_back(f);
    }
    for (const J& row : at(co, "ants")) {
        // like the web restore: a fresh ant (its own random gait phase) with the saved fields on top
        Ant a = makeAnt(0, Caste::Worker, 0, 0, col.species, sim.rand);
        for (size_t k = 0; k < cols.size() && k < row.size(); k++) if (cols[k]) cols[k]->set(a, row[k]);
        a.carryRef = 0;
        const int ref = row.size() > cols.size() ? inum(row[cols.size()]) : 0;
        if (ref && broodById.count(ref)) a.carryRef = ref;
        else if (a.carry == Carry::BROOD) a.carry = Carry::NONE;
        a.alive = true;
        col.ants.push_back(std::make_unique<Ant>(a));
    }
    const int qid = inum(at(co, "queenId"));
    col.queen = nullptr;
    for (const auto& a : col.ants) if (qid && a->id == qid) col.queen = a.get();
    col.nextId = inum(at(co, "nextId"), col.nextId);
    col.upgrades = 0;
    for (const J& u : at(co, "upgrades")) {
        if (const UpgradeDef* d = upgradeByKey(str(u))) col.upgrades |= 1u << unsigned(d->id);
        else notes.push_back("unknown upgrade '" + str(u) + "'");
    }
    {
        const J& pr = at(co, "priority");
        col.priority = {num(at(pr, "forage"), 1), num(at(pr, "dig"), 1), num(at(pr, "nurse"), 1)};
    }
    col.soldierRatio = num(at(co, "soldierRatio"), col.soldierRatio);
    {
        const J& st = at(co, "stats");
        col.stats = {};
        col.stats.born = inum(at(st, "born")); col.stats.died = inum(at(st, "died")); col.stats.foodIn = inum(at(st, "foodIn"));
        col.stats.peak = inum(at(st, "peak")); col.stats.alatesFlown = inum(at(st, "alatesFlown")); col.stats.flights = inum(at(st, "flights"));
        if (const J& c = at(st, "causes"); c.is_object()) for (const auto& [k, v] : c.items()) col.stats.causes[k] = inum(v);
    }
    col.history.clear();
    for (const J& d : at(co, "history"))
        col.history.push_back({inum(at(d, "day")), inum(at(d, "ants")), inum(at(d, "brood")), inum(at(d, "food")), inum(at(d, "nest"))});
    col.foodSpots.clear();
    for (const J& s : at(co, "foodSpots")) col.foodSpots.push_back({num(at(s, "x")), num(at(s, "y")), num(at(s, "s"), 1)});
    col.flightYear = inum(at(co, "flightYear"), -1);
    col.dead = flag(at(co, "dead"));
    col.foodDebt = num(at(co, "foodDebt"));
    col.eggAcc = num(at(co, "eggAcc"));
    col.lastDay = sim.time.day();
    SaveCodec::rebuildColonyIndex(sim, nullptr);

    // creatures (raiders are never saved by the web version; their targets are dropped)
    Creatures& cr = *sim.creatures;
    cr.list.clear();
    cr.raidActive = false;
    for (const J& c : at(m, "creatures")) {
        Creature k;
        creatureFromJ(k, c);
        k.trail.clear(); k.target = 0; k.carry = 0;
        cr.list.push_back(std::move(k));
        cr.nextId = std::max(cr.nextId, cr.list.back().id + 1);
    }

    // chronicle: emoji -> pixel icons
    sim.chronicle.clear();
    std::map<std::string, int> unknown;
    for (const J& e : at(m, "chronicle")) {
        ChronicleEntry c = chronicleFromJ(e);
        std::string icon = iconForEmoji(c.icon, c.text);
        if (icon.empty()) { unknown[c.icon]++; icon = "dot"; }
        c.icon = icon;
        sim.chronicle.push_back(std::move(c));
    }
    for (const auto& [e, n] : unknown) notes.push_back("chronicle icon '" + e + "' (" + std::to_string(n) + "x) shown as a dot");

    // story keeper: a fresh one (it knows the restored chambers and population), then the saved counters
    sim.storyKeeper = std::make_unique<StoryKeeper>(sim);
    if (const J& so = at(m, "story"); so.is_object()) {
        StoryKeeper& sk = *sim.storyKeeper;
        sk.eggs = inum(at(so, "eggs"));
        sk.eggMile = inum(at(so, "eggMile"));
        sk.popMile = inum(at(so, "popMile"));
        sk.firsts.clear();
        if (const J& f = at(so, "firsts"); f.is_object())
            for (const auto& [k, v] : f.items()) if (flag(v)) sk.firsts.insert(k);
        sk.chamberDone.clear();
        sk.chamberPlanned.clear();
        for (int id : ints(at(so, "done"))) sk.chamberDone.insert(id);
        for (int id : ints(at(so, "planned"))) sk.chamberPlanned.insert(id);
    }

    nest.refresh();
    col.refreshStores();
    sim.rand.setState(state4(at(m, "rand")));   // continue the saved random stream
}

} // namespace ant::io
