#include "sim/Ant.h"

#include "core/Rng.h"
#include "sim/Data.h"

namespace ant {

namespace {
const char* const CASTE_KEYS[] = {"worker", "soldier", "queen", "male", "princess"};
const char* const CASTE_LABELS[] = {"Worker", "Soldier", "Queen", "Male (winged)", "Princess (winged)"};
const char* const TASK_KEYS[] = {"rest", "dig", "forage", "scout", "nurse", "trash", "defend", "queen", "flight"};
const char* const STAGE_NAMES[] = {"Egg", "Larva", "Pupa"};
} // namespace

const char* casteKey(Caste c) { return CASTE_KEYS[size_t(c)]; }
const char* casteLabel(Caste c) { return CASTE_LABELS[size_t(c)]; }
std::optional<Caste> casteFromKey(const std::string& key) {
    for (size_t i = 0; i < size_t(Caste::Count); i++) if (key == CASTE_KEYS[i]) return Caste(i);
    return std::nullopt;
}

const char* taskKey(Task t) { return TASK_KEYS[size_t(t)]; }
std::optional<Task> taskFromKey(const std::string& key) {
    for (size_t i = 0; i < size_t(Task::Count); i++) if (key == TASK_KEYS[i]) return Task(i);
    return std::nullopt;
}

const char* stageName(int stage) { return STAGE_NAMES[stage < 0 || stage > 2 ? 0 : stage]; }

const RoleInfo& roleInfo(Role r) {
    static const RoleInfo ROLES[] = {
        {"nurse", "Nurse", "#f5ecd2"},   {"dig", "Digger", "#d98f4e"},     {"forage", "Forager", "#7fd65c"},
        {"scout", "Scout", "#f4d84a"},   {"trash", "Cleaner", "#a7ad92"},  {"defend", "Defender", "#ef5a48"},
        {"soldier", "Soldier", "#c43d30"}, {"rest", "Resting", "#8f877b"}, {"alate", "Winged", "#e2a2dc"},
        {"queen", "Queen", "#f2c94c"},
    };
    return ROLES[size_t(r)];
}

Role roleOf(const Ant& a) {
    if (a.caste == Caste::Queen) return Role::Queen;
    if (a.caste == Caste::Male || a.caste == Caste::Princess) return Role::Alate;
    if (a.caste == Caste::Soldier) return a.task == Task::Defend ? Role::Defend : Role::Soldier;
    switch (a.task) {
        case Task::Nurse: return Role::Nurse;
        case Task::Dig: return Role::Dig;
        case Task::Forage: return Role::Forage;
        case Task::Scout: return Role::Scout;
        case Task::Trash: return Role::Trash;
        case Task::Defend: return Role::Defend;
        default: return Role::Rest;
    }
}

Ant makeAnt(int id, Caste caste, int x, int y, const Species& sp, Rng& rng) {
    Ant a;
    a.id = id;
    a.caste = caste;
    a.x = x; a.y = y;
    a.hx = rng.sign(); a.hy = 0; a.dir = a.hx > 0 ? 0 : 8;
    a.age = 0;
    const double lifeMul = caste == Caste::Queen ? 40 : caste == Caste::Soldier ? 1.25 : caste == Caste::Male ? 0.4 : 1;
    a.life = rng.range(sp.lifespan[0], sp.lifespan[1]) * lifeMul;
    a.maxHp = caste == Caste::Queen ? 30 : caste == Caste::Soldier ? 6 : 2.2;
    a.maxHp *= sp.strength;
    a.hp = a.maxHp;
    const double base = caste == Caste::Queen ? 0.06 : caste == Caste::Soldier ? 0.16 : 0.2;
    a.speed = base * sp.speed * (0.9 + rng.next() * 0.2);
    a.task = caste == Caste::Queen ? Task::Queen : Task::Rest;
    a.moveAcc = rng.next();
    a.wdir = rng.sign();
    a.fx = x; a.fy = y;
    return a;
}

} // namespace ant
