// Where the simulation spends its time, by function and source line (core/Sampler).
//   AntTests.exe _sample
#include "Test.h"

#include "core/Rng.h"
#include "core/Sampler.h"
#include "sim/Colony.h"
#include "sim/Nest.h"
#include "sim/Sim.h"

using namespace ant;

// Same colony as the 32x benchmark.
TEST(_sample, colony_ticks) {
    SimOptions o;
    o.seed = "BENCH-1";
    o.biome = "meadow";
    o.randState = std::array<uint32_t, 4>{7, 7, 7, 7};
    o.fastState = std::array<uint32_t, 4>{8, 8, 8, 8};
    Sim sim(o);
    Colony& col = *sim.colony;
    Rng rng(std::array<uint32_t, 4>{1, 1, 2, 3});
    const auto qs = sim.nest->ofType(ChamberType::Queen);
    for (int k = 0; k < 300; k++) {
        const auto p = col.floorSpot(*qs[0], rng);
        col.addAnt(Caste::Worker, p[0], p[1]).age = rng.range(0, 20);
    }
    for (int k = 0; k < 1800; k++) { sim.tick(); sim.outbox.clear(); }
    Sampler s;
    s.start();
    for (int k = 0; k < 8000; k++) { sim.tick(); sim.outbox.clear(); }
    s.stop();
    for (const auto& line : s.report(15, 30)) test::note(line);
}
