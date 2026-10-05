#include "sim/Sim.h"

#include <algorithm>
#include <cctype>
#include <vector>

#include "core/JsMath.h"
#include "sim/Colony.h"
#include "sim/Creatures.h"
#include "sim/Data.h"
#include "sim/Events.h"
#include "sim/Nav.h"
#include "sim/Nest.h"
#include "sim/Physics.h"
#include "sim/Plants.h"
#include "sim/Story.h"
#include "sim/Weather.h"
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
    fast = FastRng(opts.fastState ? *opts.fastState : cryptoState());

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
    weather = std::make_unique<Weather>(*this);
    static const std::array<WeatherState, 4> startWeather = {WeatherState::Clear, WeatherState::Partly, WeatherState::Clear, WeatherState::Overcast};
    weather->state = rng.pick(startWeather);
    weather->next = weather->pickNext(rand);
    physics = std::make_unique<Physics>(*this);
    if (opts.events) events = std::make_unique<Events>(*this);
    nest = std::make_unique<Nest>(*this);
    Rng nestRng = rng.fork("nest");
    nest->foundColony(nestRng);
    if (opts.colony) {
        nav = std::make_unique<Nav>(*this);
        colony = std::make_unique<Colony>(*this, opts.start);
        creatures = std::make_unique<Creatures>(*this);
        nav->computeAll();   // (the web version also computes once before the colony exists; no side effects)
    }
    chronicleReady = true;
    if (colony) storyKeeper = std::make_unique<StoryKeeper>(*this);
    speedCap = 64;
    plants->update(rand, time.season(), weather->droughtDays, events ? events->mastDays : 0, 0);
}

Sim::~Sim() = default;

bool Sim::colonyHas(std::string_view upgrade) const { return colony && colony->has(upgrade); }

void Sim::tick() {
    const int64_t t = time.tick;
    time.tick++;
    weather->update();
    physics->step();
    if (t % 30 == 0) nest->update();
    if (nav) nav->tick();
    if (colony) colony->update();
    if (creatures) creatures->update();
    if (storyKeeper && t % 30 == 15) storyKeeper->update();
    if (t % 30 == 0) plants->update(rand, time.season(), weather->droughtDays, events ? events->mastDays : 0, 30.0 / DAY_TICKS);
    if (plants->drawnSeason != time.season() || (plants->dirty && t % 120 == 0)) plants->render(time.season());
    if (events) events->update();
    // pheromone evaporation (sliced)
    if ((t & 7) == 0) decayPheromone(t >> 3);
    // spring thaw raises the water table a little
    if (t % 600 == 0) {
        const int s = time.season(), d = time.dayOfSeason();
        physics->seasonalWT = s == 0 ? js::round(18 * (1 - double(d) / SEASON_DAYS)) : s == 3 ? js::round(10.0 * d / SEASON_DAYS) : 0;
    }
}

void Sim::decayPheromone(int64_t k) {
    World& w = *world;
    auto& pher = w.pher;
    const int W = w.W;
    const int y0 = std::max(0, w.minSurf - 80);
    const double y1 = std::min<double>(w.H, w.surfBase + 60);
    const int slices = 8, s = int(k % slices);
    const double decay = colonyHas("trails") ? 0.985 : 0.97;
    for (int y = y0 + s; y < y1; y += slices) {
        const int row = y * W;
        for (int x = 0; x < W; x++) {
            const double v = pher[row + x];   // Float32Array read: compare in double like the JS
            if (v > 0) pher[row + x] = v < 0.01 ? 0.0f : float(v * decay);
        }
    }
}

} // namespace ant
