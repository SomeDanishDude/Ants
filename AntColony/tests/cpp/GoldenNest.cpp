// Nest founding vs the web prototype (tests/golden/nest.json from antGoldenNest in tests/js/golden.js):
// the Sim built up to the nest plan, before any colony exists.
#include "Test.h"

#include <algorithm>

#include "core/Hash.h"
#include "sim/Nest.h"
#include "sim/Sim.h"
#include "sim/World.h"

using namespace ant;

namespace {

template <class F> std::string one(F&& fn) { Fnv1a h; fn(h); return test::hex8(h.value()); }

void hashNest(Fnv1a& h, const Nest& nest) {
    for (const auto& c : nest.chambers) {
        h.f64(c->id); h.str(chamberInfo(c->type).key); h.f64(c->cx); h.f64(c->cy); h.f64(c->rx); h.f64(c->ry);
        for (int i : c->cells) h.f64(i);
    }
    for (const auto& e : nest.entrances) { h.f64(e.x); h.f64(e.y); }
    for (int i : nest.planned) h.f64(i);
    for (const auto& p : nest.tunnelPts) { h.f64(p[0]); h.f64(p[1]); }
    h.f64(nest.pct); h.f64(double(nest.frontier.size()));
}

const nlohmann::json& cases() {
    static nlohmann::json j = test::loadJson(test::testsDir() / "golden" / "nest.json");
    return j;
}

} // namespace

TEST(golden, nest_founding) {
    CHECK_EQ(cases().size(), size_t(13));
    for (const auto& c : cases()) {
        SimOptions o;
        o.seed = c["seed"].get<std::string>();
        if (!c["biome"].is_null()) o.biome = c["biome"].get<std::string>();
        o.randState = std::array<uint32_t, 4>{1, 2, 3, 4};
        const Sim sim(o);
        const Nest& nest = *sim.nest;
        const std::string name = o.seed + "/" + (o.biome.empty() ? "(random)" : o.biome);

        const auto& wantCh = c["chambers"];
        CHECK_EQ(nest.chambers.size(), wantCh.size());
        for (size_t k = 0; k < std::min(nest.chambers.size(), wantCh.size()); k++) {
            const Chamber& ch = *nest.chambers[k];
            const auto& w = wantCh[k];
            CHECK_EQ(std::string(chamberInfo(ch.type).key), w[0].get<std::string>());
            CHECK_EQ(ch.cx, w[1].get<int>()); CHECK_EQ(ch.cy, w[2].get<int>());
            CHECK_EQ(ch.rx, w[3].get<int>()); CHECK_EQ(ch.ry, w[4].get<int>());
            CHECK_EQ(ch.cells.size(), w[5].get<size_t>());
            CHECK_EQ(ch.floorY, w[6].get<int>()); CHECK_EQ(ch.cap, w[7].get<int>());
        }
        const auto& wantE = c["entrances"];
        CHECK_EQ(nest.entrances.size(), wantE.size());
        for (size_t k = 0; k < std::min(nest.entrances.size(), wantE.size()); k++) {
            CHECK_EQ(nest.entrances[k].x, wantE[k][0].get<int>());
            CHECK_EQ(nest.entrances[k].y, wantE[k][1].get<int>());
            CHECK_EQ(nest.entrances[k].shaft.size(), wantE[k][2].get<size_t>());
        }
        CHECK_EQ(nest.planned.size(), c["planned"].get<size_t>());
        CHECK_EQ(nest.tunnelPts.size(), c["tunnelPts"].get<size_t>());
        CHECK_EQ(nest.frontier.size(), c["frontier"].get<size_t>());
        CHECK_EQ(nest.workCells.size(), c["workCells"].get<size_t>());
        CHECK_EQ(nest.totalPlan, c["totalPlan"].get<int>());
        CHECK_EQ(nest.pct, c["pct"].get<double>());

        const std::string got = one([&](Fnv1a& h) { hashNest(h, nest); });
        CHECK_EQ(got, c["nest"].get<std::string>());
        CHECK_EQ(one([&](Fnv1a& h) { for (int i : nest.frontier) h.f64(i); for (int i : nest.workCells) h.f64(i); }), c["frontierHash"].get<std::string>());
        CHECK_EQ(one([&](Fnv1a& h) { h.bytes(sim.world->flags.data(), sim.world->flags.bytes()); }), c["flags"].get<std::string>());
        CHECK_EQ(one([&](Fnv1a& h) { h.bytes(nest.chamberMap.data(), nest.chamberMap.bytes()); }), c["chamberMap"].get<std::string>());
        CHECK(sim.world->guardsIntact());
        test::note(name + (got == c["nest"].get<std::string>() ? " nest ok, " : " NEST DIFFERS, ") + std::to_string(nest.chambers.size()) +
                   " chambers, " + std::to_string(nest.planned.size()) + " planned cells");
    }
}
