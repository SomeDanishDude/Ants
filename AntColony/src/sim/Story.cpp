#include "sim/Story.h"

#include "core/JsMath.h"
#include "sim/Sim.h"

namespace ant {

const char* storyKindKey(StoryKind k) {
    static const char* KEYS[] = {"info", "good", "bad", "warn"};
    return KEYS[size_t(k)];
}

const ChronicleEntry* storyEvent(Sim& sim, const std::string& text, const StoryOpts& opts) {
    if (!sim.chronicleReady) return nullptr;
    ChronicleEntry e;
    e.day = sim.dayNumber();
    e.clock = sim.time.clock();
    e.text = text;
    e.kind = opts.kind;
    e.icon = opts.icon;
    if (opts.x) e.x = int(js::round(*opts.x));
    if (opts.y) e.y = int(js::round(*opts.y));
    e.major = opts.major;
    sim.chronicle.push_back(e);
    if (sim.chronicle.size() > 500) sim.chronicle.erase(sim.chronicle.begin());
    SimEvent ev;
    ev.kind = SimEvent::Kind::Story;
    ev.entry = e;
    ev.label = opts.label;
    sim.outbox.push_back(std::move(ev));
    return &sim.chronicle.back();
}

} // namespace ant
