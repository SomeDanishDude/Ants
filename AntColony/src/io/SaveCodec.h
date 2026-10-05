#pragma once
// Internal to the save code: the JSON <-> simulation mapping. SaveCodec is a friend of the sim
// classes that keep private state (physics, nav, colony indexes, story keeper).
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "io/Save.h"
#include "sim/Ant.h"
#include "sim/Creatures.h"
#include "sim/Nest.h"
#include "sim/Plants.h"
#include "sim/SimEvents.h"
#include "sim/Weather.h"

namespace ant {
class Sim;
}

namespace ant::io {

using J = nlohmann::ordered_json;

struct SaveCodec {
    // version 2 (native)
    static J writeMeta(const Sim& sim);
    static std::vector<uint8_t> writeBin(const Sim& sim);
    static void readMeta(Sim& sim, const J& m);
    static void readBin(Sim& sim, const std::vector<uint8_t>& bin);
    // version 1 (web) import
    static void importWeb(Sim& sim, const J& m, const std::vector<uint8_t>& bin, std::vector<std::string>& notes);
    // shared: rebuild what loading does not store (plant raster, nav fields)
    static void finishLoad(Sim& sim);
    // colony lookup maps and counts; broodAt = saved (cell, brood id) pairs, or null to derive them
    static void rebuildColonyIndex(Sim& sim, const std::vector<std::pair<int, int>>* broodAt);
};

// Lenient readers (web saves are JavaScript values: numbers may be null or fractional).
double num(const J& j, double def = 0);
int inum(const J& j, int def = 0);
int64_t i64(const J& j, int64_t def = 0);
bool flag(const J& j, bool def = false);
std::string str(const J& j, const std::string& def = {});
const J& at(const J& obj, const char* key);   // null when missing
std::vector<int> ints(const J& j);
std::array<uint32_t, 4> state4(const J& j);  // RNG state (the web stores signed int32s)
Path pathFromJ(const J& j);

// Per-field mapping with the web version's property names (shared by both formats).
struct AntField { const char* key; J (*get)(const Ant&); void (*set)(Ant&, const J&); };
struct CreatureField { const char* key; J (*get)(const Creature&); void (*set)(Creature&, const J&); };
const std::vector<AntField>& antFields();
const std::vector<CreatureField>& creatureFields();
const AntField* antField(const std::string& key);

void creatureFromJ(Creature& c, const J& o);
ChronicleEntry chronicleFromJ(const J& o);
Plant plantFromJ(const J& o);
std::vector<Cloud> cloudsFromJ(const J& a);
std::unique_ptr<Chamber> chamberFromJ(const J& o);
std::vector<Entrance> entrancesFromJ(const J& a);

} // namespace ant::io
