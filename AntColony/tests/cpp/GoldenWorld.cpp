// World generation vs the web prototype: terrain, plants, flora raster (4 seasons), clouds,
// backdrop and stars, and the fully constructed Sim (world, nest, colony, runtime RNG state) must
// hash exactly like tests/golden/worldgen.json (see tests/js/golden.js).
#include "Test.h"
#include "GoldenHash.h"

#include <algorithm>
#include <cctype>
#include <format>
#include <memory>

#include "core/Hash.h"
#include "core/Rng.h"
#include "gfx/ProcArt.h"
#include "sim/Colony.h"
#include "sim/Data.h"
#include "sim/Plants.h"
#include "sim/Sim.h"
#include "sim/Weather.h"
#include "sim/World.h"

using namespace ant;
using namespace golden;

namespace {

std::string upper(std::string s) {
    for (auto& c : s) c = char(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

struct Generated {
    std::string biomeKey, speciesKey;
    std::unique_ptr<World> world;
    std::unique_ptr<Plants> plants;
    std::array<uint32_t, 4> rngAfterPlants{};
    std::string terrain, terrainMat, terrainShade, terrainMoist, terrainSurf;   // fingerprints before plants
};

// Replicates the start of the JS Sim constructor (sim.js) up to and including plant generation.
Generated generate(const std::string& seedIn, const std::string& biomeIn) {
    Generated g;
    const std::string seed = upper(seedIn);
    Rng rng(seed);
    if (!biomeIn.empty() && biomeIndex(biomeIn) >= 0) {
        g.biomeKey = biomeIn;
    } else {
        std::vector<std::string> keys;
        for (const auto& b : biomes()) keys.push_back(b.key);
        g.biomeKey = rng.pick(keys);
    }
    const Biome& biome = biomes()[size_t(biomeIndex(g.biomeKey))];
    Rng spRng = rng.fork("species");
    g.speciesKey = speciesList()[size_t(pickSpecies(spRng, g.biomeKey))].key;

    g.world = std::make_unique<World>(1280, 640);
    World& w = *g.world;
    Rng terrainRng = rng.fork("terrain");
    generateTerrain(w, terrainRng, biome);
    int minS = 1000000000;
    for (int x = 0; x < w.W; x++) minS = std::min<int>(minS, w.surf[size_t(x)]);
    w.minSurf = minS;
    g.terrain = one([&](Fnv1a& h) { hashWorldArrays(h, w); });
    g.terrainMat = one([&](Fnv1a& h) { hashGrid(h, w.mat); });
    g.terrainShade = one([&](Fnv1a& h) { hashGrid(h, w.shade); });
    g.terrainMoist = one([&](Fnv1a& h) { hashGrid(h, w.moist); });
    g.terrainSurf = one([&](Fnv1a& h) { h.bytes(w.surf.data(), w.surf.size() * sizeof(int16_t)); });

    g.plants = std::make_unique<Plants>(w);
    Rng plantRng = rng.fork("plants");
    g.plants->generate(plantRng, biome);
    g.rngAfterPlants = rng.state();
    return g;
}

const nlohmann::json& cases() {
    static nlohmann::json j = test::loadJson(test::testsDir() / "golden" / "worldgen.json");
    return j;
}

std::string label(const nlohmann::json& c) {
    return c["seed"].get<std::string>() + "/" + (c["biome"].is_null() ? std::string("(random)") : c["biome"].get<std::string>());
}

} // namespace

TEST(golden, world_cases_loaded) {
    CHECK(cases().is_array());
    CHECK_EQ(cases().size(), size_t(13));
}

TEST(golden, terrain_and_plants) {
    for (const auto& c : cases()) {
        const std::string name = label(c);
        const auto g = generate(c["seed"].get<std::string>(), c["biome"].is_null() ? "" : c["biome"].get<std::string>());
        const World& w = *g.world;
        const bool terrainOk = g.terrain == c["terrain"].get<std::string>();
        if (!terrainOk) {
            const auto& parts = c["terrainParts"];
            test::note(name + " terrain parts: mat " + g.terrainMat + "/" + parts["mat"].get<std::string>() +
                       "  shade " + g.terrainShade + "/" + parts["shade"].get<std::string>() +
                       "  moist " + g.terrainMoist + "/" + parts["moist"].get<std::string>() +
                       "  surf " + g.terrainSurf + "/" + parts["surf"].get<std::string>());
        }
        CHECK_EQ(g.biomeKey, c["biomeKey"].get<std::string>());
        CHECK_EQ(g.speciesKey, c["speciesKey"].get<std::string>());
        CHECK_EQ(g.terrain, c["terrain"].get<std::string>());
        CHECK(w.guardsIntact());

        const std::string plants = one([&](Fnv1a& h) { hashPlants(h, g.plants->list); hashGrid(h, w.mat); hashGrid(h, w.shade); });
        CHECK_EQ(g.plants->list.size(), c["plantCount"].get<size_t>());
        CHECK_EQ(plants, c["plants"].get<std::string>());
        for (size_t i = 0; i < 4; i++) CHECK_EQ(g.rngAfterPlants[i], c["rngAfterPlants"][i].get<uint32_t>());
        test::note(name + (terrainOk ? " terrain ok" : " TERRAIN DIFFERS") + ", " + std::to_string(g.plants->list.size()) + " plants");
    }
}

TEST(golden, flora_four_seasons) {
    for (const auto& c : cases()) {
        auto g = generate(c["seed"].get<std::string>(), c["biome"].is_null() ? "" : c["biome"].get<std::string>());
        Plants& pl = *g.plants;
        for (int s = 0; s < 4; s++) {
            pl.render(s);
            const std::string got = one([&](Fnv1a& h) {
                h.bytes(pl.flora.data(), pl.flora.size() * sizeof(uint32_t));
                for (const auto& p : pl.list) {
                    const PlantBounds b = p.hasBounds ? p.bounds : PlantBounds{};
                    h.f64(b.x0); h.f64(b.x1); h.f64(b.y0); h.f64(b.y1);
                }
            });
            const std::string want = c["flora"][size_t(s)].get<std::string>();
            if (got != want) test::note(label(c) + " season " + std::to_string(s));
            CHECK_EQ(got, want);
        }
        CHECK(g.world->guardsIntact());
    }
}

TEST(golden, clouds_backdrop_stars) {
    for (const auto& c : cases()) {
        const auto g = generate(c["seed"].get<std::string>(), c["biome"].is_null() ? "" : c["biome"].get<std::string>());
        const Biome& biome = biomes()[size_t(biomeIndex(g.biomeKey))];
        const RenderArt art = makeRenderArt(upper(c["seed"].get<std::string>()), g.world->W, g.world->surfBase, biome.backdrop.style);
        const std::string clouds = one([&](Fnv1a& h) {
            for (const auto& tone : art.clouds.tones)
                for (const auto& sp : tone) { h.f64(sp.w); h.f64(sp.h); h.bytes(sp.px.data(), sp.px.size() * sizeof(uint32_t)); }
        });
        const std::string backdrop = one([&](Fnv1a& h) {
            for (const auto& L : art.backdrop) {
                h.f64(L.p);
                for (const auto& it : L.items) { h.f64(it.x); h.str(it.kind); h.f64(it.h); h.f64(it.r); h.f64(it.puffs); h.f64(it.off); }
                for (const auto& hp : L.hills) { h.f64(hp[0]); h.f64(hp[1]); }
            }
        });
        const std::string stars = one([&](Fnv1a& h) { for (const auto& s : art.stars) { h.f64(s.x); h.f64(s.y); h.f64(s.phase); h.f64(s.size); } });
        CHECK_EQ(clouds, c["clouds"].get<std::string>());
        CHECK_EQ(backdrop, c["backdrop"].get<std::string>());
        CHECK_EQ(stars, c["stars"].get<std::string>());
    }
}

// Sim construction: clock and starting weather (state, next state from the runtime RNG, time left).
TEST(golden, sim_start) {
    for (const auto& c : cases()) {
        SimOptions o;
        o.seed = c["seed"].get<std::string>();
        if (!c["biome"].is_null()) o.biome = c["biome"].get<std::string>();
        o.randState = std::array<uint32_t, 4>{1, 2, 3, 4};
        const Sim sim(o);
        const auto& s = c["sim"];
        CHECK_EQ(sim.biomeKey, c["biomeKey"].get<std::string>());
        CHECK_EQ(sim.speciesKey, c["speciesKey"].get<std::string>());
        CHECK_EQ(sim.startDay, s["startDay"].get<int>());
        CHECK_EQ(sim.time.tick, s["tick"].get<int64_t>());
        CHECK_EQ(std::string(sim.weather->def().key), s["weather"][0].get<std::string>());
        CHECK_EQ(std::string(weatherDef(sim.weather->next).key), s["weather"][1].get<std::string>());
        CHECK_EQ(sim.weather->timeLeft, s["weather"][2].get<double>());
    }
}

// Full Sim construction (world, nest, nav, colony with queen/workers/brood/seed store, plants) with
// fixed runtime randomness must equal the web version's `new AS.Sim({seed, biome, randState: [1,2,3,4]})`.
TEST(golden, sim_full_construction) {
    for (const auto& c : cases()) {
        SimOptions o;
        o.seed = c["seed"].get<std::string>();
        if (!c["biome"].is_null()) o.biome = c["biome"].get<std::string>();
        o.randState = std::array<uint32_t, 4>{1, 2, 3, 4};
        const Sim sim(o);
        const auto& s = c["sim"];
        const std::string name = label(c);
        const Colony& col = *sim.colony;
        const std::string world = one([&](Fnv1a& h) { hashWorldArrays(h, *sim.world); });
        const std::string nest = one([&](Fnv1a& h) { hashNest(h, *sim.nest); });
        const std::string colony = one([&](Fnv1a& h) { hashColony(h, col); });
        const std::string plants = one([&](Fnv1a& h) { hashPlants(h, sim.plants->list); });
        CHECK_EQ(world, s["world"].get<std::string>());
        CHECK_EQ(nest, s["nest"].get<std::string>());
        CHECK_EQ(colony, s["colony"].get<std::string>());
        CHECK_EQ(plants, s["plants"].get<std::string>());
        CHECK_EQ(int(col.ants.size()), s["ants"].get<int>());
        CHECK_EQ(int(col.brood.size()), s["brood"].get<int>());
        CHECK_EQ(col.foodUnits, s["food"].get<int>());
        const auto rs = sim.rand.state();
        for (size_t i = 0; i < 4; i++) CHECK_EQ(rs[i], s["rand"][i].get<uint32_t>());
        const auto& wantCh = s["chambers"];
        CHECK_EQ(sim.nest->chambers.size(), wantCh.size());
        test::note(std::format("{}: {} ants, {} brood, {} food; world {} nest {} colony {} plants {}", name, col.ants.size(), col.brood.size(),
                               col.foodUnits, world == s["world"].get<std::string>() ? "ok" : "DIFF", nest == s["nest"].get<std::string>() ? "ok" : "DIFF",
                               colony == s["colony"].get<std::string>() ? "ok" : "DIFF", plants == s["plants"].get<std::string>() ? "ok" : "DIFF"));
    }
}
