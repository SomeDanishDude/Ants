#pragma once
// Individual ants and brood (data; behaviour lives in AntBehavior.cpp). Port of ants.js / colony.js.
#include <cstdint>
#include <optional>
#include <string>

namespace ant {

class Rng;
struct Species;

enum class Caste : uint8_t { Worker, Soldier, Queen, Male, Princess, Count };
const char* casteKey(Caste c);                        // "worker", "soldier", ...
const char* casteLabel(Caste c);                      // "Worker", "Male (winged)", ...
std::optional<Caste> casteFromKey(const std::string& key);

enum class Task : uint8_t { Rest, Dig, Forage, Scout, Nurse, Trash, Defend, Queen, Flight, Count };
const char* taskKey(Task t);                          // "rest", "dig", ...
std::optional<Task> taskFromKey(const std::string& key);

enum class AntState : uint8_t { None, Feed, Fly };

namespace Carry {
enum : uint8_t { NONE = 0, DIRT = 1, FOOD = 2, BROOD = 3, TRASH = 4 };
}

struct Ant {
    int id = 0;
    Caste caste = Caste::Worker;
    int x = 0, y = 0;
    double hx = 1, hy = 0;
    int dir = 0;                 // 16 headings
    double age = 0, life = 1;    // days
    double maxHp = 1, hp = 1, speed = 0.2;
    Task task = Task::Rest;
    AntState state = AntState::None;
    uint8_t carry = Carry::NONE, carryMat = 0, carrySub = 0, carryMoist = 0;
    int carryRef = 0;            // id of the brood being carried (0 = none)
    double moveAcc = 0;
    int timer = 0, digT = 0;
    double drown = 0;
    int buried = 0;
    int memX = -1, memY = 0;
    double trail = 0;
    int wdir = 1;
    int frame = 0;
    double callow = 0;
    bool alive = true;
    int outT = 0, dumpX = -1, target = -1, stuck = 0;
    bool canStep = false;
    double fx = 0, fy = 0;
    int portions = 0;
    int badT = -1;
    double tBest = 1e9;
    int tSteps = 0;
    // created lazily in the web version
    int lost = 0, dropWalk = -1, idleT = 0, trailDir = 0;
    double reserve = 0;
};

// Rolls the per-ant randomness in exactly the web version's order.
Ant makeAnt(int id, Caste caste, int x, int y, const Species& sp, Rng& rng);

// Roles: the colour key used by the role pips, the Roles view and the legend.
enum class Role : uint8_t { Nurse, Dig, Forage, Scout, Trash, Defend, Soldier, Rest, Alate, Queen, Count };
struct RoleInfo { const char* key; const char* name; const char* color; };
const RoleInfo& roleInfo(Role r);
Role roleOf(const Ant& a);

namespace Stage {
enum : uint8_t { EGG = 0, LARVA = 1, PUPA = 2 };
}
constexpr double BROOD_DUR[3] = {1.0, 1.6, 1.4};   // days per stage
const char* stageName(int stage);                  // "Egg" / "Larva" / "Pupa"

struct Brood {
    int id = 0;
    uint8_t stage = Stage::EGG;
    Caste caste = Caste::Worker;
    int x = 0, y = 0;
    double age = 0;
    int meals = 0;
    double wet = 0;
    bool alive = true, carried = false, misplaced = false, hungry = false;
    int cell = -1;
};

} // namespace ant
