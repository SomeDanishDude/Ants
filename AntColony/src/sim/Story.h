#pragma once
// Story: the colony chronicle (port of story.js). M2: story.event(); the StoryKeeper (milestones,
// grouped deaths, disasters) follows in M4.
#include <optional>
#include <string>

#include "sim/SimEvents.h"

namespace ant {

class Sim;

struct StoryOpts {
    StoryKind kind = StoryKind::Info;
    std::optional<double> x, y;
    std::string icon = "dot";
    bool major = false;
    std::string label;
};

// Record an event in the chronicle and announce it (notice, world marker) through the outbox.
// Like the web version, nothing is recorded while the Sim is still being constructed.
const ChronicleEntry* storyEvent(Sim& sim, const std::string& text, const StoryOpts& opts = {});

} // namespace ant
