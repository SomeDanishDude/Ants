#pragma once
// Sim: owns every subsystem and advances them one tick at a time (port of sim.js).
// Construction order matches the JS exactly, because the seed RNG is shared between the steps.
// Subsystems are added milestone by milestone: M1 = world, plants, clock, nest founding;
// M2 weather + physics; M3 nav + colony; M4 creatures, events, story keeper.
#include <array>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/Rng.h"
#include "sim/SimEvents.h"
#include "sim/Time.h"

namespace ant {

class World;
class Plants;
class Nest;
class Weather;
class Physics;
class Nav;
class Colony;
class Events;
class Creatures;
class StoryKeeper;
struct Biome;
struct Species;

struct SimOptions {
    std::string seed;                       // empty = random
    std::string biome, species;             // empty / unknown = picked from the seed
    int W = 1280, H = 640;
    std::optional<std::array<uint32_t, 4>> randState;   // runtime randomness; default = OS entropy
    std::optional<std::array<uint32_t, 4>> fastState;   // physics randomness; default = OS entropy
    std::optional<int> startSeason;
    std::string start = "young";             // colony start: "young" (queen + workers + brood) or "founding"
    bool colony = true;                      // false: world + nest plan only (how the web golden harness ran some stages)
    bool events = true;                      // false: no Events subsystem at all (tests comparing with web runs that had it off)
};

// Per-subsystem time spent in Sim::tick (attach to Sim::profile in benchmarks).
struct TickProfile {
    std::array<double, 11> ns{};
    int64_t ticks = 0;
    static const char* name(int k);
};

class Sim {
public:
    explicit Sim(const SimOptions& opts = {});
    ~Sim();

    void tick();
    int dayNumber() const { return time.day() - startDay + 1; }
    bool colonyHas(std::string_view upgrade) const;   // colony.has(id); false before the colony exists

    std::string seed, biomeKey, speciesKey;
    const Biome* biome = nullptr;
    const Species* species = nullptr;
    Rng rand;                               // runtime randomness (OS-seeded unless given)
    FastRng fast;                           // physics randomness (replaces Math.random)
    std::unique_ptr<World> world;
    std::unique_ptr<Plants> plants;
    int startDay = 0;
    Time time;
    std::unique_ptr<Weather> weather;
    std::unique_ptr<Physics> physics;
    std::unique_ptr<Events> events;
    std::unique_ptr<Nest> nest;
    std::unique_ptr<Nav> nav;
    std::unique_ptr<Colony> colony;
    std::unique_ptr<Creatures> creatures;
    std::unique_ptr<StoryKeeper> storyKeeper;
    std::vector<ChronicleEntry> chronicle;
    bool chronicleReady = false;            // story events are dropped while constructing (like the JS)
    int speedCap = 64;
    std::vector<SimEvent> outbox;           // drained by the presentation every frame
    TickProfile* profile = nullptr;         // benchmarks only

private:
    void decayPheromone(int64_t k);
};

} // namespace ant
