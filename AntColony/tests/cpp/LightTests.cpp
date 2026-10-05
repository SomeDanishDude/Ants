// G2 underground light (render/LightField): the incrementally kept field must equal a fresh build
// of the same world, and the light must be where it belongs.
#include "Test.h"

#include <algorithm>
#include <chrono>
#include <format>

#include "render/LightField.h"
#include "sim/Nest.h"
#include "sim/Sim.h"
#include "sim/Weather.h"
#include "sim/World.h"

using namespace ant;

namespace {
std::unique_ptr<Sim> lightSim(const char* seed) {
    SimOptions o;
    o.seed = seed;
    o.biome = "meadow";
    o.randState = std::array<uint32_t, 4>{3, 1, 4, 1};
    o.fastState = std::array<uint32_t, 4>{5, 9, 2, 6};
    return std::make_unique<Sim>(o);
}

int differences(const LightField& a, const LightField& b) {
    int n = 0;
    for (size_t i = 0; i < a.meta().size(); i++) n += a.meta()[i] != b.meta()[i];
    return n;
}
} // namespace

// Digging, cave-ins, a deluge (water in the tunnels, puddles) and chambers being added: after each
// stretch the incremental field (and a finished sweep) equals one built from scratch.
TEST(light, incremental_matches_rebuild) {
    auto sim = lightSim("LIGHT-1");
    LightField live;
    live.update(*sim->world, sim->nest.get());
    double us = 0;
    int updates = 0;
    for (int k = 1; k <= 6000; k++) {
        if (k == 1500) sim->weather->force(WeatherState::Deluge, 0.25);
        sim->tick();
        sim->outbox.clear();
        const auto t0 = std::chrono::steady_clock::now();
        live.update(*sim->world, sim->nest.get());
        us += std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count();
        updates++;
        if (k % 1500) continue;
        for (int s = 0; s < 4; s++) live.update(*sim->world, sim->nest.get());   // finish the sweep
        LightField fresh;
        fresh.update(*sim->world, sim->nest.get());
        const int diff = differences(live, fresh);
        test::note(std::format("tick {}: {} cells differ, {} chambers, {:.0f} us per update", k, diff, sim->nest->chambers.size(), us / updates));
        CHECK_EQ(diff, 0);
        int shown = 0;
        const World& w = *sim->world;
        for (size_t i = 0; i < live.meta().size() && shown < 6; i++)
            if (live.meta()[i] != fresh.meta()[i]) {
                shown++;
                test::note(std::format("   cell {},{}: live {:06x} fresh {:06x} (mat {} bg {})", i % w.W, i / w.W, live.meta()[i], fresh.meta()[i], int(w.mat[i]), int(w.bg[i])));
            }
    }
}

TEST(light, where_the_light_is) {
    auto sim = lightSim("LIGHT-2");
    for (int k = 0; k < 3000; k++) { sim->tick(); sim->outbox.clear(); }
    LightField f;
    f.update(*sim->world, sim->nest.get());
    const World& w = *sim->world;
    const auto& meta = f.meta();
    auto R = [&](int i) { return int(meta[size_t(i)] & 255); };
    auto G = [&](int i) { return int((meta[size_t(i)] >> 8) & 255); };
    auto B = [&](int i) { return int((meta[size_t(i)] >> 16) & 255); };
    // daylight right inside every entrance
    for (const Entrance& e : sim->nest->entrances) {
        int best = 0;
        for (int y = e.y; y < std::min(w.H, e.y + 6); y++)
            for (int x = std::max(0, e.x - 2); x <= std::min(w.W - 1, e.x + 2); x++) best = std::max(best, R(y * w.W + x));
        test::note(std::format("entrance x={} y={}: daylight {}", e.x, e.y, best));
        CHECK(best >= 200);
    }
    // the queen's chamber glows, brightest near its middle; walls get some of it
    const auto queens = sim->nest->ofType(ChamberType::Queen);
    CHECK(!queens.empty());
    for (const Chamber* c : queens) {
        int best = 0, wall = 0;
        for (int i : c->cells) best = std::max(best, G(i));
        for (int i : c->cells)
            for (int d : {-1, 1, -w.W, w.W})
                if (w.mat[i + d] != M::AIR && w.mat[i + d] != M::FOOD && w.mat[i + d] != M::WATER) wall = std::max(wall, G(i + d));
        test::note(std::format("queen chamber {}: glow {}, wall {}", c->id, best, wall));
        CHECK(best >= 230);
        CHECK(wall > 0 && wall < best);
    }
    // nurseries glow from their dug part, at most 75% of the queen's chamber
    for (const Chamber* c : sim->nest->ofType(ChamberType::Brood)) {
        int best = 0, open = 0;
        for (int i : c->cells) {
            best = std::max(best, G(i));
            open += w.bg[i] && (w.mat[i] == M::AIR || w.mat[i] == M::WATER || w.mat[i] == M::FOOD);
        }
        test::note(std::format("nursery {}: glow {} ({} of {} cells dug)", c->id, best, open, c->cells.size()));
        CHECK(best <= 192);
        CHECK(!open || best > 0);
    }
    // occlusion only in open dug space
    int occluded = 0;
    for (size_t i = 0; i < meta.size(); i++) {
        if (!B(int(i))) continue;
        occluded++;
        const uint8_t m = w.mat[i];
        CHECK(w.bg[i] && (m == M::AIR || m == M::WATER || m == M::FOOD));
    }
    test::note(std::format("{} occluded cells", occluded));
    CHECK(occluded > 100);
}
