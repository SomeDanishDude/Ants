#pragma once
// Saving and loading colonies.
//  - Native saves (version 2) hold the complete simulation state, so a loaded game continues
//    exactly like the one that was saved (same RNG streams, same caches).
//  - Web saves (version 1, exported from the old browser version) are imported: the world is
//    regenerated from the seed (restoring what the web save never stored, like the soil shading),
//    then everything the save holds is laid over it.
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace ant {
class Sim;
}

namespace ant::io {

// What the menu shows for "Continue" (also stored next to the autosave as JSON).
struct SaveInfo {
    int day = 0, ants = 0;
    std::string biome, species, seed;
    int64_t when = 0;   // ms since 1970 (UTC)
};
SaveInfo infoOf(const Sim& sim);
std::string infoToJson(const SaveInfo& info);
bool infoFromJson(const std::string& json, SaveInfo& out);

struct Snapshot {
    std::string json;
    std::vector<uint8_t> bin;
    SaveInfo info;
};

// Captures the full state (call on the thread that runs the sim). First it brings the two caches
// that a load rebuilds (navigation fields, plant raster) up to date on the live sim, so the saved
// game and the loaded one continue identically.
Snapshot snapshot(Sim& sim);
// Packs a snapshot into .antsave bytes (safe to call on a worker thread).
std::vector<uint8_t> encode(const Snapshot& s, int level = 6);

struct LoadResult {
    std::unique_ptr<Sim> sim;
    int version = 0;                   // 1 = web save (imported), 2 = native
    std::vector<std::string> notes;    // importer remarks (unknown icons, dropped fields, ...)
};
LoadResult load(const std::vector<uint8_t>& bytes);   // throws std::runtime_error with a readable message

// Pixel-icon id for an emoji used by the web version's chronicle ("" if unknown).
std::string iconForEmoji(const std::string& emoji, const std::string& text = {});

} // namespace ant::io
