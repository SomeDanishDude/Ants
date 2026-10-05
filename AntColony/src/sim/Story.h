#pragma once
// Story: the colony chronicle (port of story.js). story.event() records located, clickable events;
// the StoryKeeper turns simulation happenings into them: grouped death reports, milestones,
// chambers started / finished / flooding, cave-ins and starvation.
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "sim/SimEvents.h"

namespace ant {

class Sim;
struct Ant;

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

std::string roleName(const Ant& a);   // "digger", "forager", "soldier", "winged ant", ...

namespace io { struct SaveCodec; }

class StoryKeeper {
    friend struct io::SaveCodec;
public:
    explicit StoryKeeper(Sim& sim);

    void death(const Ant& a, const std::string& cause);   // grouped and told on the next flush
    void flush(bool force);
    void update();                                         // every 30 ticks
    void caveIn(int i);                                    // from physics

    Sim& sim;
    int popMile = 0, eggMile = 0;
    int eggs = 0;
    std::set<int> chamberDone, chamberPlanned;
    std::set<std::string> firsts;                          // first-time hatch stories already told

private:
    struct DeathGroup { int n = 0; int x = 0, y = 0; std::vector<std::string> who; };
    std::vector<std::pair<std::string, DeathGroup>> deaths_;   // insertion order, like a JS Map
    int64_t flushAt_ = 0;
    std::map<int, int64_t> lastFlood_;
    std::map<int, int64_t> lastCave_;                      // chamber id (0 = tunnels) -> tick
    bool starvingTold_ = false;
};

} // namespace ant
