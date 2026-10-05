#pragma once
// Colony: queen, brood life cycle, food economy, task allocation, upgrades, nuptial flights
// (port of colony.js). Ants and brood live in unique_ptrs (stable addresses); other objects refer
// to them by id. Dead entries are swept every 600 ticks like the web version.
#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "sim/Ant.h"

namespace ant {

class Rng;
class Sim;
class World;
class Nest;
struct Chamber;
struct Species;

enum class Up : uint8_t { Walls, Trails, Fertility, WeatherSense, Thermo, Rafting, Soldiers, Granary, Deep, Aphids, Nuptial, Count };
struct UpgradeDef { Up id; const char* key; const char* name; int cost; int pop; const char* desc; };
const std::array<UpgradeDef, size_t(Up::Count)>& upgradeDefs();
const UpgradeDef* upgradeByKey(std::string_view key);

struct FoodSpot { double x = 0, y = 0, s = 1; };
struct ColonyStats {
    int born = 0, died = 0;
    std::map<std::string, int> causes;
    int foodIn = 0, peak = 0, alatesFlown = 0, flights = 0;
};
struct DayRecord { int day = 0, ants = 0, brood = 0, food = 0, nest = 0; };
struct Priority { double forage = 1, dig = 1, nurse = 1; };

namespace io { struct SaveCodec; }

class Colony {
    friend struct io::SaveCodec;
public:
    Colony(Sim& sim, const std::string& start = "young");

    bool has(Up u) const { return (upgrades >> unsigned(u)) & 1u; }
    bool has(std::string_view key) const;
    double broodTemp(double depth) const;
    int population() const { return alive_; }
    int workers() const { return workers_; }

    // setup
    void spawnInitial(const std::string& mode);
    std::array<int, 2> floorSpot(const Chamber& c, Rng& rng) const;
    Ant& addAnt(Caste caste, int x, int y);
    Brood& newBrood(uint8_t stage, Caste caste);
    // brood
    void placeBrood(Brood& b, int nx, int ny, const Chamber* chamber);
    void pickBrood(Brood& b, Ant& carrier);
    void killBrood(Brood& b, const std::string& cause);
    Brood* broodById(int id);
    Brood* broodAtCell(int cell);
    void unplaceBrood(Brood& b);           // take it off its floor cell (snatched / eaten)
    Ant* antById(int id);
    // death
    void kill(Ant& a, const std::string& cause);
    void lightningAt(int x, int y);
    // per tick
    void update();
    void refreshStores();
    double consumeGrain();
    bool spend(double units);
    bool buy(Up id);
    void slowUpdate(double dt);
    Caste chooseCaste();
    void eclose(Brood& b);
    void scanTrash();
    void addSpot(double x, double y);
    void allocate();
    void checkFlight();
    void dailyRecord();
    Ant* antAt(double x, double y, double r = 3);
    Brood* broodNear(double x, double y, double r = 2);

    Sim& sim;
    World& world;
    Nest& nest;
    const Species& species;
    std::vector<std::unique_ptr<Ant>> ants;
    std::vector<std::unique_ptr<Brood>> brood;
    Ant* queen = nullptr;
    int nextId = 1;
    uint32_t upgrades = 0;
    Priority priority;
    double soldierRatio = 0.12;
    int foodUnits = 0;
    std::vector<int> foodCells;
    double foodDebt = 0;
    std::vector<int> trashWork;
    int trashCount = 0;
    std::vector<int> pickupWork;
    int hungryLarvae = 0;
    std::vector<FoodSpot> foodSpots;
    double eggAcc = 0, honeyAcc = 0;
    ColonyStats stats;
    std::vector<DayRecord> history;
    bool dead = false;
    double starving = 0;
    int flightYear = -1;
    bool flightActive = false;
    bool canForage = true;
    std::array<int, size_t(Task::Count)> taskCounts{};
    int lastDay = -1;
    double plugTimer = 0;

private:
    std::unordered_map<int, Brood*> broodAt_;     // cell -> brood lying there
    std::unordered_map<int, Brood*> broodById_;
    int alive_ = 0, workers_ = 0;
};

} // namespace ant
