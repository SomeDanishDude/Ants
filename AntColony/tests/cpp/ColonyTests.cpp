// M3 gate: colony behaviour over several in-game days compared with web-version runs, the
// stuck/oscillation probe (moves vs unique cells), state invariants, and the 32x tick-rate target.
#include "Test.h"

#include <algorithm>
#include <chrono>
#include <format>
#include <map>
#include <set>
#include <unordered_map>

#include "core/JsMath.h"
#include "core/Rng.h"
#include "sim/Colony.h"
#include "sim/Nav.h"
#include "sim/Nest.h"
#include "sim/Sim.h"
#include "sim/World.h"

using namespace ant;

namespace {

struct DayStats {
    int day = 0, pop = 0, brood = 0, food = 0, nest = 0, chambers = 0, born = 0, died = 0, foodIn = 0, osc = 0, movers = 0;
    std::map<std::string, int> tasks;
};

// Same probe as the web harness: over the last 1200 ticks of each day, an ant that moved at least
// 60 times but only ever stood on <= 6 different cells is oscillating.
DayStats runDay(Sim& sim) {
    Colony& col = *sim.colony;
    const int W = sim.world->W;
    struct Track { int moves = 0; std::set<int> cells; int last = -1; };
    std::unordered_map<int, Track> track;
    for (int t = 0; t < DAY_TICKS; t++) {
        sim.tick();
        sim.outbox.clear();
        if (t >= DAY_TICKS - 1200) {
            for (const auto& a : col.ants) {
                if (!a->alive || a->state == AntState::Fly) continue;
                Track& r = track[a->id];
                const int i = a->y * W + a->x;
                if (r.last < 0) r.last = i;
                if (i != r.last) { r.moves++; r.last = i; }
                r.cells.insert(i);
            }
        }
    }
    DayStats s;
    for (const auto& [id, r] : track) {
        if (r.moves >= 60) { s.movers++; if (r.cells.size() <= 6) s.osc++; }
    }
    s.day = sim.dayNumber();
    s.pop = col.population();
    for (const auto& b : col.brood) if (b->alive) s.brood++;
    s.food = col.foodUnits;
    s.nest = int(js::round(sim.nest->pct * 100));
    s.chambers = int(sim.nest->chambers.size());
    s.born = col.stats.born; s.died = col.stats.died; s.foodIn = col.stats.foodIn;
    for (const auto& a : col.ants) if (a->alive) s.tasks[taskKey(a->task)]++;
    return s;
}

std::string fmt(const DayStats& s) {
    std::string tasks;
    for (const auto& [k, v] : s.tasks) tasks += std::format("{}:{} ", k, v);
    return std::format("day {}: pop {} brood {} food {} nest {}% chambers {} born {} died {} foodIn {} osc {}/{} | {}", s.day, s.pop, s.brood,
                       s.food, s.nest, s.chambers, s.born, s.died, s.foodIn, s.osc, s.movers, tasks);
}

void checkInvariants(Sim& sim, const std::string& when) {
    const Colony& col = *sim.colony;
    const Nest& nest = *sim.nest;
    const World& w = *sim.world;
    std::set<int> ids;
    bool idsUnique = true, carryOk = true;
    for (const auto& a : col.ants) {
        if (!ids.insert(a->id).second) idsUnique = false;
        if (a->alive && a->carry == Carry::BROOD && a->carryRef) {
            Brood* b = const_cast<Colony&>(col).broodById(a->carryRef);
            if (b && b->alive && !b->carried) carryOk = false;   // a live brood item being carried must be marked carried
        }
        if (a->alive && a->state != AntState::Fly && !w.inb(a->x, a->y)) carryOk = false;
    }
    for (const auto& b : col.brood) if (!ids.insert(b->id).second) idsUnique = false;
    bool mapOk = true;
    for (const auto& c : nest.chambers)
        for (int i : c->cells) if (nest.chamberMap[i] != c->id) mapOk = false;
    std::set<int> planned(nest.planned.begin(), nest.planned.end());
    const bool plannedUnique = planned.size() == nest.planned.size();
    if (!idsUnique || !carryOk || !mapOk || !plannedUnique || !w.guardsIntact())
        test::note(std::format("{}: ids {} carry/pos {} chamberMap {} plannedUnique {} guards {}", when, idsUnique, carryOk, mapOk, plannedUnique, w.guardsIntact()));
    CHECK(idsUnique);
    CHECK(carryOk);
    CHECK(mapOk);
    CHECK(plannedUnique);
    CHECK(w.guardsIntact());
}

} // namespace

// Web reference runs (meadow, events/creatures off, 1x nav scheduling), days 2-4:
//   BEHAV-1 [11,22,33,44]: pop 20/22/23  brood 17/18/18  nest 66/87/85%  born 0/2/3   died 0  foodIn 0/1/5    osc 0
//   BEHAV-2 [55,66,77,88]: pop 20/22/28  brood 20/19/15  nest 80/86/76%  born 4/6/12  died 1  foodIn 15/25/48 osc 0
//   BEHAV-1 [99,1,23,45]:  pop 17/18/15  brood 15/16/16  nest 81/91/81%  born 1/2/2   died 0/0/3 foodIn 0      osc 0
TEST(colony, behaviour_matches_web_bands) {
    struct Run { const char* seed; std::array<uint32_t, 4> rand; };
    const Run runs[] = {{"BEHAV-1", {11, 22, 33, 44}}, {"BEHAV-2", {55, 66, 77, 88}}, {"BEHAV-1", {99, 1, 23, 45}}};
    int oscTotal = 0, moversTotal = 0;
    for (const Run& run : runs) {
        SimOptions o;
        o.seed = run.seed;
        o.biome = "meadow";
        o.randState = run.rand;
        o.fastState = std::array<uint32_t, 4>{run.rand[3], run.rand[2], run.rand[1], run.rand[0]};
        o.events = false;   // the web runs had events and creatures switched off
        Sim sim(o);
        test::note(std::format("{} [{},{},{},{}]", run.seed, run.rand[0], run.rand[1], run.rand[2], run.rand[3]));
        for (int d = 0; d < 3; d++) {
            const DayStats s = runDay(sim);
            test::note("  " + fmt(s));
            oscTotal += s.osc;
            moversTotal += s.movers;
            checkInvariants(sim, std::format("{} day {}", run.seed, s.day));
            // bands around the web runs (wide: the physics RNG differs and colonies are small)
            CHECK(s.pop >= 10 && s.pop <= 40);
            CHECK(s.brood >= 6 && s.brood <= 32);
            CHECK(s.nest >= 50 && s.nest <= 100);
            CHECK(s.chambers >= 2 && s.chambers <= 6);
            CHECK(s.died <= 8);
        }
    }
    test::note(std::format("oscillating ants: {} of {} busy ants ({:.1f}%)", oscTotal, moversTotal, moversTotal ? 100.0 * oscTotal / moversTotal : 0));
    CHECK(oscTotal * 20 <= moversTotal);   // under 5%
}

TEST(colony, founding_queen_digs_alone) {
    SimOptions o;
    o.seed = "FOUND-1";
    o.biome = "meadow";
    o.start = "founding";
    o.randState = std::array<uint32_t, 4>{3, 1, 4, 1};
    o.fastState = std::array<uint32_t, 4>{5, 9, 2, 6};
    o.events = false;   // as in the web reference run
    Sim sim(o);
    Colony& col = *sim.colony;
    CHECK(col.queen != nullptr);
    CHECK_EQ(col.population(), 1);
    // Web reference (same seed + randState): a lone queen digs slowly (nest 2% -> 6% over two days,
    // the royal chamber not reached yet) and lays 11 eggs in that time.
    const double pct0 = sim.nest->pct;
    for (int k = 0; k < 2 * DAY_TICKS; k++) { sim.tick(); sim.outbox.clear(); }
    test::note(std::format("after two days: queen {} task {}, nest {:.0f}% -> {:.0f}%, brood {}", col.queen && col.queen->alive ? "alive" : "dead",
                           col.queen ? taskKey(col.queen->task) : "-", pct0 * 100, sim.nest->pct * 100, col.brood.size()));
    CHECK(col.queen && col.queen->alive);
    CHECK(col.queen && col.queen->task == Task::Dig);
    CHECK(sim.nest->pct > pct0);
    CHECK(col.brood.size() >= 5 && col.brood.size() <= 20);
    checkInvariants(sim, "founding");
}

// A mid-size colony for the benchmarks: 300 extra workers of mixed ages in the royal chamber,
// run for 1800 ticks so the tasks spread out.
static std::unique_ptr<Sim> benchColony() {
    SimOptions o;
    o.seed = "BENCH-1";
    o.biome = "meadow";
    o.randState = std::array<uint32_t, 4>{7, 7, 7, 7};
    o.fastState = std::array<uint32_t, 4>{8, 8, 8, 8};
    auto sim = std::make_unique<Sim>(o);
    Colony& col = *sim->colony;
    Rng rng(std::array<uint32_t, 4>{1, 1, 2, 3});
    const auto qs = sim->nest->ofType(ChamberType::Queen);
    for (int k = 0; k < 300; k++) {
        const auto p = col.floorSpot(*qs[0], rng);
        Ant& a = col.addAnt(Caste::Worker, p[0], p[1]);
        a.age = rng.range(0, 20);
    }
    for (int k = 0; k < 1800; k++) { sim->tick(); sim->outbox.clear(); }
    return sim;
}

// Where a tick's time goes (informational; no gate).
TEST(bench, profile) {
    auto simp = benchColony();
    Sim& sim = *simp;
    TickProfile prof;
    sim.profile = &prof;
    for (int k = 0; k < 6000; k++) { sim.tick(); sim.outbox.clear(); }
    sim.profile = nullptr;
    double total = 0;
    for (double v : prof.ns) total += v;
    std::string s = std::format("{} ants, {:.1f} us/tick:", sim.colony->population(), total / prof.ticks / 1000);
    for (int k = 0; k < int(prof.ns.size()); k++)
        s += std::format(" {} {:.1f}us ({:.0f}%)", TickProfile::name(k), prof.ns[size_t(k)] / prof.ticks / 1000, prof.ns[size_t(k)] / total * 100);
    test::note(s);
}

TEST(bench, colony_32x) {
    auto simp = benchColony();
    Sim& sim = *simp;
    Colony& col = *sim.colony;
    const auto t0 = std::chrono::steady_clock::now();
    const int n = 6000;
    for (int k = 0; k < n; k++) { sim.tick(); sim.outbox.clear(); }
    const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    const double tps = n / secs;
    test::note(std::format("{} ants: {:.0f} ticks/s = {:.1f}x real time (target: 32x = 1920 ticks/s, gate 2400)", col.population(), tps, tps / 60));
#ifdef NDEBUG
    CHECK(tps >= 2400);
#endif
    checkInvariants(sim, "bench");
}
