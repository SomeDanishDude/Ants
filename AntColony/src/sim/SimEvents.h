#pragma once
// The sim -> presentation outbox (replaces the web version's AS.bus and direct renderer pushes).
// The sim appends; the game drains it once per frame (banners, notices, markers, effects, sounds).
#include <cstdint>
#include <optional>
#include <string>

namespace ant {

enum class StoryKind : uint8_t { Info, Good, Bad, Warn };
const char* storyKindKey(StoryKind k);   // "info" / "good" / "bad" / "warn"

// One chronicle line (story.js event record). `icon` is a pixel-icon id (e.g. "lightning").
struct ChronicleEntry {
    int day = 0;
    std::string clock, text;
    StoryKind kind = StoryKind::Info;
    std::string icon = "dot";
    std::optional<int> x, y;
    bool major = false;
};

struct SimEvent {
    enum class Kind : uint8_t {
        Story,          // chronicle entry added (entry + label)
        WeatherChanged, // a = new state key, b = previous state key, forced
        StormWarning,   // a = coming state key
        Lightning,      // x, y
        Effect,         // a = effect kind ("ring" / "soul"), x, y, life (frames), r0, color (0xAABBGGRR, 0 = default)
        Banner,         // text, b = sub line, storyKind
        Notice,         // text, storyKind
    };
    Kind kind = Kind::Notice;
    std::string a, b, text, label;
    double x = 0, y = 0;
    int life = 0;
    double r0 = 0;
    uint32_t color = 0;
    bool forced = false;
    StoryKind storyKind = StoryKind::Info;
    ChronicleEntry entry;
};

} // namespace ant
