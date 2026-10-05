// M2 gate: weather + physics run long without corrupting the world, a deluge floods the dug nest
// and it drains again afterwards, and the tick rate is measured.
#include "Test.h"

#include <chrono>
#include <cmath>
#include <format>

#include "sim/Materials.h"
#include "sim/Nest.h"
#include "sim/Physics.h"
#include "sim/Sim.h"
#include "sim/Weather.h"
#include "sim/World.h"

using namespace ant;

namespace {

std::unique_ptr<Sim> makeSim(const std::string& seed, const std::string& biome) {
    SimOptions o;
    o.seed = seed;
    o.biome = biome;
    o.randState = std::array<uint32_t, 4>{1, 2, 3, 4};
    o.fastState = std::array<uint32_t, 4>{5, 6, 7, 8};
    auto sim = std::make_unique<Sim>(o);
    sim->nest->excavateAll();   // an open nest for the water to find (the colony does this in M3)
    return sim;
}

// Invariants that must hold after any number of ticks.
void checkWorld(const Sim& sim, const std::string& when) {
    const World& w = *sim.world;
    int badMat = 0, nanPher = 0;
    for (int i = 0; i < w.N; i++) {
        if (w.mat[i] >= M::COUNT) badMat++;
        if (!std::isfinite(w.pher[i])) nanPher++;
    }
    const Weather& we = *sim.weather;
    const bool weatherOk = std::isfinite(we.cloud) && std::isfinite(we.rain) && std::isfinite(we.wind) && std::isfinite(we.fog) &&
                           std::isfinite(we.temp) && std::isfinite(we.timeLeft) && std::isfinite(we.droughtDays);
    if (badMat || nanPher || !weatherOk || !w.guardsIntact())
        test::note(std::format("{}: badMat={} nanPher={} weatherOk={} guards={}", when, badMat, nanPher, weatherOk, w.guardsIntact()));
    CHECK_EQ(badMat, 0);
    CHECK_EQ(nanPher, 0);
    CHECK(weatherOk);
    CHECK(w.guardsIntact());
}

int waterInNest(const Sim& sim) {
    const World& w = *sim.world;
    int n = 0;
    for (int i : sim.nest->planned) if (w.mat[i] == M::WATER) n++;
    return n;
}

int waterAll(const Sim& sim) {
    const World& w = *sim.world;
    int n = 0;
    for (int i = 0; i < w.N; i++) if (w.mat[i] == M::WATER) n++;
    return n;
}

double ticksPerSecond(Sim& sim, int n) {
    const auto t0 = std::chrono::steady_clock::now();
    for (int k = 0; k < n; k++) sim.tick();
    const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    return n / std::max(1e-9, s);
}

} // namespace

TEST(physics, soak_all_weathers) {
    for (const char* biome : {"meadow", "forest", "tropical"}) {
        auto sim = makeSim("SOAK-1", biome);
        const WeatherState seq[] = {WeatherState::Rain, WeatherState::Storm, WeatherState::Deluge, WeatherState::Clear,
                                    WeatherState::Heat, WeatherState::Fog, WeatherState::Windy, WeatherState::Rain};
        int ticks = 0;
        for (WeatherState s : seq) {
            sim->weather->force(s, 1.0);
            for (int k = 0; k < 2500; k++) sim->tick();
            ticks += 2500;
            checkWorld(*sim, std::format("{} after {} ticks ({})", biome, ticks, weatherDef(s).key));
            sim->outbox.clear();
        }
        test::note(std::format("{}: {} ticks, {} storms, {} cave-ins, {} water cells, day {}", biome, ticks,
                               sim->weather->stormCount, sim->physics->collapses, waterAll(*sim), sim->dayNumber()));
    }
}

TEST(physics, winter_snow_then_thaw) {
    auto sim = makeSim("SOAK-1", "forest");
    // jump to midwinter: precipitation falls as snow and lies on the ground
    sim->time.tick = int64_t(3 * SEASON_DAYS + 5) * DAY_TICKS + DAY_TICKS / 2;
    sim->weather->force(WeatherState::Rain, 2.0);
    int snow = 0;
    for (int k = 0; k < 6000; k++) sim->tick();
    for (int i = 0; i < sim->world->N; i++) if (sim->world->mat[i] == M::SNOW) snow++;
    test::note(std::format("midwinter rain: temp {:.1f}C, snowing={}, {} snow cells", sim->weather->temp, sim->weather->precipSnow, snow));
    CHECK(snow > 200);
    checkWorld(*sim, "after snow");
}

// Same scenario as the web reference runs (GOLD-A meadow, nest dug out, 6000 ticks of deluge, then
// one day of heat): the web version peaked at 25 / 25 / 22 nest water cells and was down to
// 2 / 2 / 4 cells after the dry day. The physics RNG differs, so compare within a band.
TEST(physics, deluge_floods_then_drains) {
    for (uint32_t run = 0; run < 3; run++) {
        SimOptions o;
        o.seed = "GOLD-A";
        o.biome = "meadow";
        o.randState = std::array<uint32_t, 4>{1, 2, 3, 4};
        o.fastState = std::array<uint32_t, 4>{11 + run, 22, 33, 44};
        o.colony = false;   // the web reference runs had no ants either
        o.events = false;   // ... and no random events
        Sim sim(o);
        sim.nest->excavateAll();
        const int before = waterInNest(sim);
        sim.weather->force(WeatherState::Deluge, 1.0);
        int peak = 0;
        for (int k = 0; k < 6000; k++) {
            sim.tick();
            if (k % 250 == 0) peak = std::max(peak, waterInNest(sim));
        }
        peak = std::max(peak, waterInNest(sim));
        sim.weather->force(WeatherState::Heat, 3.0);
        std::string dry;
        for (int k = 0; k < DAY_TICKS; k++) {
            sim.tick();
            if (k % 1500 == 1499) dry += std::to_string(waterInNest(sim)) + " ";
        }
        const int after = waterInNest(sim);
        test::note(std::format("run {}: nest water peak {} (of {} nest cells), drying every 1500 ticks: {}", run, peak,
                               sim.nest->planned.size(), dry));
        CHECK_EQ(before, 0);
        CHECK(peak >= 12 && peak <= 45);   // the deluge reaches into the tunnels (web: 22-25)
        CHECK(after * 4 <= peak);          // and soaks away / evaporates again (web: 2-4 left)
        checkWorld(sim, "after flood");
    }
}

TEST(physics, lightning_strike) {
    auto sim = makeSim("GOLD-A", "scrub");
    World& w = *sim->world;
    // a sandy column, so the strike fuses a fulgurite into it
    const int x = 300;
    const int gy = w.colTop(x);
    for (int k = 0; k < 6; k++) w.mat[(gy + k) * w.W + x] = M::SAND;
    sim->outbox.clear();
    sim->weather->strike(x);
    CHECK(sim->weather->lightning.has_value());
    CHECK_EQ(sim->weather->lightning->path.size(), size_t(15));
    CHECK_EQ(int(sim->weather->lightning->path.back()[1]), gy);
    CHECK_EQ(w.mat[gy * w.W + x], uint8_t(M::ROCK));
    bool announced = false;
    for (const auto& ev : sim->outbox) if (ev.kind == SimEvent::Kind::Lightning && int(ev.x) == x) announced = true;
    CHECK(announced);
    for (int k = 0; k < 14; k++) sim->tick();
    CHECK(!sim->weather->lightning.has_value());   // the bolt fades after 14 ticks
}

TEST(bench, tick_rate) {
    auto sim = makeSim("GOLD-A", "meadow");
    const double idle = ticksPerSecond(*sim, 3000);
    sim->weather->force(WeatherState::Deluge, 1.0);
    for (int k = 0; k < 1500; k++) sim->tick();
    const double storm = ticksPerSecond(*sim, 3000);
    test::note(std::format("world + starting colony: {:.0f} ticks/s calm, {:.0f} ticks/s in a deluge ({:.1f}x / {:.1f}x real time at 60 ticks/s)",
                           idle, storm, idle / 60, storm / 60));
    CHECK(storm > 60);   // at least real time even in a debug build
}
