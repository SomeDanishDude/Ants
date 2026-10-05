#include "sim/Sim.h"

#include <algorithm>
#include <cctype>
#include <vector>

#include "core/JsMath.h"
#include "sim/Data.h"
#include "sim/Nest.h"
#include "sim/Plants.h"
#include "sim/World.h"

namespace ant {

Sim::Sim(const SimOptions& opts) {
    seed = opts.seed.empty() ? randomSeed() : opts.seed;
    for (auto& c : seed) c = char(std::toupper(static_cast<unsigned char>(c)));
    Rng rng(seed);
    if (!opts.biome.empty() && biomeIndex(opts.biome) >= 0) {
        biomeKey = opts.biome;
    } else {
        std::vector<std::string> keys;
        for (const auto& b : biomes()) keys.push_back(b.key);
        biomeKey = rng.pick(keys);
    }
    biome = &biomes()[size_t(biomeIndex(biomeKey))];
    Rng spRng = rng.fork("species");
    const int sp = !opts.species.empty() && speciesIndex(opts.species) >= 0 ? speciesIndex(opts.species) : pickSpecies(spRng, biomeKey);
    species = &speciesList()[size_t(sp)];
    speciesKey = species->key;

    // runtime randomness is seeded from the OS (true randomness), world shape from the seed
    rand = Rng(opts.randState ? *opts.randState : cryptoState());

    world = std::make_unique<World>(opts.W, opts.H);
    Rng terrainRng = rng.fork("terrain");
    generateTerrain(*world, terrainRng, *biome);
    int minS = 1000000000;
    for (int x = 0; x < world->W; x++) minS = std::min<int>(minS, world->surf[size_t(x)]);
    world->minSurf = minS;

    plants = std::make_unique<Plants>(*world);
    Rng plantRng = rng.fork("plants");
    plants->generate(plantRng, *biome);

    const int startSeason = opts.startSeason ? *opts.startSeason : (rng.chance(0.75) ? 0 : 1);
    startDay = startSeason * SEASON_DAYS + (startSeason == 0 ? rng.irange(0, 3) : rng.irange(0, 4));
    time.tick = int64_t(startDay) * DAY_TICKS + int64_t(js::round(7.2 * HOUR_TICKS));
    static const std::array<std::string, 4> startWeather = {"clear", "partly", "clear", "overcast"};
    weatherState = rng.pick(startWeather);
    // M2: weather.next = weather.pickNext(rand); physics
    nest = std::make_unique<Nest>(*this);
    Rng nestRng = rng.fork("nest");
    nest->foundColony(nestRng);
    // M3: nav; colony    M4: creatures, story keeper
    plants->update(rand, time.season(), 0, 0, 0);
}

Sim::~Sim() = default;

} // namespace ant
