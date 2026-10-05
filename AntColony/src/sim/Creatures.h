#pragma once
// Other animals: spiders, centipedes, moles, birds, earthworms and raiding rival ants
// (port of creatures.js). Creatures refer to ants and brood by id.
#include <array>
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <vector>

namespace ant {

class Sim;
class Rng;
struct Ant;
struct Entrance;

enum class CreatureType : uint8_t { Spider, Centipede, Mole, Bird, Worm, Raider, Count };
struct CreatureDef {
    const char* key;
    const char* name;
    double hp, speed, bite;
    int cd;
    int appetite[2];
    int food;
    double reach;
};
const CreatureDef& creatureDef(CreatureType t);
std::optional<CreatureType> creatureFromKey(const std::string& key);

enum class CState : uint8_t { Approach, Chase, Leave, Dive, Climb };
const char* cstateKey(CState s);

struct Creature {
    int id = 0;
    CreatureType type = CreatureType::Spider;
    double x = 0, y = 0, fx = 0, fy = 0;
    double hp = 1, maxHp = 1;
    bool alive = true;
    int dir = 1;
    double acc = 0;
    int cd = 0, ate = 0, appetite = 0, age = 0;
    CState state = CState::Approach;
    std::deque<std::array<int, 2>> trail;   // most recent first, at most 14
    int frame = 0;
    bool threat = false;
    int target = 0;      // bird: id of the ant it is diving at
    int carry = 0;       // raider: id of the brood it snatched
    double antDmg = 0;
    int preyId = 0;
    double chaseBest = 1e9;
    int chaseSteps = 0, ignoreId = 0, ignoreT = 0, lurk = 0;
    std::optional<int> goal;
    double wob = 0;
};

struct SpawnOpts { std::optional<int> dir; std::optional<double> acc; };

class Creatures {
public:
    explicit Creatures(Sim& sim);

    int threatCount() const;
    Creature* nearest(double x, double y, double r);   // excluding birds and worms
    Creature* at(double x, double y, double r = 4);
    Creature* byId(int id);
    Creature& spawn(CreatureType type, std::optional<double> x = std::nullopt, std::optional<double> y = std::nullopt, const SpawnOpts& extra = {});
    void lightningAt(int x, int y);
    void die(Creature& c, const std::string& cause);
    void checkRaidOver();
    void update();

    Sim& sim;
    std::vector<Creature> list;
    int nextId = 1;
    bool raidActive = false;
    int raidKilled = 0;

private:
    bool nearNest(const Creature& c, double r = 70) const;
    void antsBite(Creature& c);
    bool biteAnt(Creature& c, const CreatureDef& d);
    bool stepNav(Creature& c, int f);
    bool surfaceWalk(Creature& c, double tx);
    void hunter(Creature& c, bool invades);
    const Ant* preyNear(const Creature& c, bool surfaceOnly, double range) const;
    bool travel(Creature& c, double tx);
    bool chaseStep(Creature& c, double tx, double ty, bool mayEnter);
    const Entrance* nearestEntrance(const Creature& c) const;
    void mole(Creature& c);
    void bird(Creature& c);
    void worm(Creature& c);
    void pushTrail(Creature& c, int x, int y);
};

} // namespace ant
