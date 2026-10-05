#pragma once
// Sim: owns every subsystem and advances them one tick at a time (port of sim.js).
// Construction order matches the JS exactly, because the seed RNG is shared between the steps.
// Subsystems are added milestone by milestone: M1 = world, plants, clock; M2 weather + physics;
// M3 nest, nav, colony; M4 creatures, events, story.
#include <array>
#include <memory>
#include <optional>
#include <string>

#include "core/Rng.h"
#include "sim/Time.h"

namespace ant {

class World;
class Plants;
class Nest;
struct Biome;
struct Species;

struct SimOptions {
    std::string seed;                       // empty = random
    std::string biome, species;             // empty / unknown = picked from the seed
    int W = 1280, H = 640;
    std::optional<std::array<uint32_t, 4>> randState;   // runtime randomness; default = OS entropy
    std::optional<int> startSeason;
};

class Sim {
public:
    explicit Sim(const SimOptions& opts = {});
    ~Sim();

    std::string seed, biomeKey, speciesKey;
    const Biome* biome = nullptr;
    const Species* species = nullptr;
    Rng rand;                               // runtime randomness (OS-seeded unless given)
    std::unique_ptr<World> world;
    std::unique_ptr<Plants> plants;
    int startDay = 0;
    Time time;
    std::string weatherState;               // M2: becomes the Weather subsystem
    double seasonalWT = 0;                  // M2: physics.seasonalWT (spring thaw raises the water table)
    std::unique_ptr<Nest> nest;

    int dayNumber() const { return time.day() - startDay + 1; }
};

} // namespace ant
