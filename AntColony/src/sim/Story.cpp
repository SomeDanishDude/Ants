#include "sim/Story.h"

#include <algorithm>
#include <cmath>

#include "core/JsMath.h"
#include "sim/Ant.h"
#include "sim/Colony.h"
#include "sim/Nest.h"
#include "sim/Sim.h"
#include "sim/World.h"

namespace ant {

namespace {

const int MILESTONES_POP[] = {25, 50, 100, 250, 500, 750, 1000, 1500, 2000, 3000};
const int MILESTONES_EGGS[] = {100, 500, 1000, 2500, 5000, 10000};

std::string lowerName(ChamberType t) {
    std::string s = chamberInfo(t).name;
    for (auto& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

const char* chamberIcon(ChamberType t) {
    static const char* I[] = {"queen", "brood", "granary", "midden", "gallery"};
    return I[size_t(t)];
}

bool contains(const std::string& s, const char* part) { return s.find(part) != std::string::npos; }

std::string verb(const std::string& cause, bool plural) {
    const std::string be = plural ? "were" : "was";
    if (cause == "drowned") return "drowned";
    if (cause == "starvation") return "starved";
    if (cause == "old age") return "died of old age";
    if (cause == "froze") return "froze to death";
    if (cause == "heatstroke") return "died of heatstroke";
    if (cause == "lightning") return be + " struck by lightning";
    if (cause.rfind("crushed", 0) == 0) return be + " crushed in a cave-in";
    if (cause.rfind("eaten by", 0) == 0) return be + " " + cause;
    if (cause == "killed by raiders") return be + " killed by raiders";
    return "died (" + cause + ")";
}

std::string placeName(Sim& sim, int x, int y) {
    const World& w = *sim.world;
    if (!w.inb(x, y)) return "";
    if (sim.nest) {
        if (const Chamber* c = sim.nest->chamberAt(x, y)) return " in the " + lowerName(c->type);
    }
    if (w.bg[y * w.W + x] == 0) return " outside";
    return " in the tunnels";
}

std::string withThousands(int n) {
    std::string s = std::to_string(n), out;
    for (size_t k = 0; k < s.size(); k++) {
        if (k && (s.size() - k) % 3 == 0) out += ',';
        out += s[k];
    }
    return out;
}

} // namespace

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

std::string roleName(const Ant& a) {
    switch (a.caste) {
        case Caste::Worker:
            switch (a.task) {
                case Task::Dig: return "digger";
                case Task::Forage: return "forager";
                case Task::Scout: return "scout";
                case Task::Nurse: return "nurse";
                case Task::Trash: return "cleaner";
                case Task::Defend: return "defender";
                case Task::Queen: return "queen";
                case Task::Flight: return "winged ant";
                default: return "worker";
            }
        case Caste::Soldier: return "soldier";
        case Caste::Queen: return "queen";
        default: return "winged ant";
    }
}

StoryKeeper::StoryKeeper(Sim& s) : sim(s) {
    // things that already exist at the start aren't news
    if (sim.nest) {
        for (const auto& c : sim.nest->chambers) {
            chamberPlanned.insert(c->id);
            if (c->type == ChamberType::Queen) chamberDone.insert(c->id);
        }
    }
    const int pop = sim.colony ? sim.colony->population() : 0;
    while (popMile < int(std::size(MILESTONES_POP)) && pop >= MILESTONES_POP[popMile]) popMile++;
}

void StoryKeeper::death(const Ant& a, const std::string& cause) {
    if (cause == "flew away") return;
    auto it = std::find_if(deaths_.begin(), deaths_.end(), [&](const auto& p) { return p.first == cause; });
    if (it == deaths_.end()) { deaths_.push_back({cause, DeathGroup{0, a.x, a.y, {}}}); it = deaths_.end() - 1; }
    DeathGroup& d = it->second;
    d.n++; d.x = a.x; d.y = a.y;
    if (d.who.size() < 3) d.who.push_back(roleName(a));
    // a little pale wisp rises where the ant died (drawn only if it's on screen)
    SimEvent ev;
    ev.kind = SimEvent::Kind::Effect;
    ev.a = "soul"; ev.x = a.x; ev.y = a.y - 2; ev.life = 70;
    sim.outbox.push_back(std::move(ev));
    if (a.caste == Caste::Queen) flush(true);
}

void StoryKeeper::flush(bool force) {
    if (!force && sim.time.tick < flushAt_) return;
    flushAt_ = sim.time.tick + int64_t(js::round(HOUR_TICKS * 0.75));
    for (const auto& [cause, d] : deaths_) {
        const std::string where = placeName(sim, d.x, d.y);
        const bool big = d.n >= 5;
        const std::string text = d.n == 1 ? "A " + d.who[0] + " " + verb(cause, false) + where + "."
                                          : std::to_string(d.n) + " ants " + verb(cause, true) + where + ".";
        const char* icon = contains(cause, "drown") ? "drop"
                           : contains(cause, "cave") || contains(cause, "crushed") ? "rocks"
                           : contains(cause, "eaten") || contains(cause, "raider") ? "swords"
                           : contains(cause, "starv") ? "leaf"
                           : contains(cause, "old") ? "hourglass"
                           : contains(cause, "froze") ? "snowflake"
                           : contains(cause, "lightning") ? "lightning"
                                                           : "grave";
        if (cause == "old age" && d.n < 3) continue;   // quiet passings aren't news
        StoryOpts o;
        o.kind = cause == "old age" ? StoryKind::Info : StoryKind::Bad;
        o.x = d.x; o.y = d.y; o.icon = icon; o.major = big;
        if (d.n > 1) o.label = std::to_string(d.n) + " dead";
        storyEvent(sim, text, o);
    }
    deaths_.clear();
}

void StoryKeeper::update() {
    if (!sim.colony || !sim.nest) return;
    const Colony& col = *sim.colony;
    const Nest& nest = *sim.nest;
    const World& w = *sim.world;
    flush(false);
    // milestones
    const int pop = col.population();
    while (popMile < int(std::size(MILESTONES_POP)) && pop >= MILESTONES_POP[popMile]) {
        const int m = MILESTONES_POP[popMile++];
        StoryOpts o;
        o.kind = StoryKind::Good; o.icon = "party"; o.major = m >= 100;
        if (col.queen) { o.x = col.queen->x; o.y = col.queen->y; }
        storyEvent(sim, "The colony has grown to " + std::to_string(m) + " ants!", o);
        if (m >= 100) {
            SimEvent ev;
            ev.kind = SimEvent::Kind::Banner;
            ev.text = std::to_string(m) + " ANTS";
            ev.b = "Day " + std::to_string(sim.dayNumber()) + ": the colony keeps growing.";
            ev.storyKind = StoryKind::Good;
            sim.outbox.push_back(std::move(ev));
        }
    }
    while (eggMile < int(std::size(MILESTONES_EGGS)) && eggs >= MILESTONES_EGGS[eggMile]) {
        const int m = MILESTONES_EGGS[eggMile++];
        StoryOpts o;
        o.kind = StoryKind::Good; o.icon = "queen";
        if (col.queen) { o.x = col.queen->x; o.y = col.queen->y; }
        storyEvent(sim, "The queen has laid her " + withThousands(m) + "th egg.", o);
    }
    // chambers planned / finished
    for (const auto& c : nest.chambers) {
        if (!chamberPlanned.count(c->id)) {
            chamberPlanned.insert(c->id);
            StoryOpts o;
            o.icon = "pickaxe"; o.x = c->cx; o.y = c->cy;
            if (sim.time.tick > 60) storyEvent(sim, "The colony starts digging a new " + lowerName(c->type) + ".", o);
        }
        if (!chamberDone.count(c->id)) {
            size_t dug = 0;
            for (int i : c->cells) {
                const uint8_t m = w.mat[i];
                if (m == M::AIR || m == M::WATER || m == M::FOOD || m == M::CORPSE || m == M::WASTE) dug++;
            }
            if (dug >= c->cells.size() * 0.97) {
                chamberDone.insert(c->id);
                StoryOpts o;
                o.kind = StoryKind::Good; o.icon = chamberIcon(c->type); o.x = c->cx; o.y = c->cy;
                if (sim.time.tick > 60) storyEvent(sim, "The new " + lowerName(c->type) + " is finished.", o);
            }
        }
    }
    // flooding chambers
    if (sim.time.tick % 240 == 0) {
        for (const auto& c : nest.chambers) {
            size_t water = 0;
            for (int i : c->cells) if (w.mat[i] == M::WATER) water++;
            const auto it = lastFlood_.find(c->id);
            const double last = it == lastFlood_.end() ? -1e9 : double(it->second);
            if (water > c->cells.size() * 0.18 && sim.time.tick - last > DAY_TICKS * 0.5) {
                lastFlood_[c->id] = sim.time.tick;
                StoryOpts o;
                o.kind = StoryKind::Bad; o.icon = "wave"; o.x = c->cx; o.y = c->cy;
                o.major = c->type == ChamberType::Brood || c->type == ChamberType::Queen;
                storyEvent(sim, "The " + lowerName(c->type) + " is flooding!", o);
            }
        }
    }
    // starvation
    if (col.starving > 0.3 && !starvingTold_) {
        starvingTold_ = true;
        StoryOpts o;
        o.kind = StoryKind::Bad; o.icon = "leaf"; o.major = true;
        storyEvent(sim, "The colony is starving! Foragers can't bring in enough food.", o);
    } else if (col.starving == 0) {
        starvingTold_ = false;
    }
}

// a cave-in happened at cell i (called from physics)
void StoryKeeper::caveIn(int i) {
    if (!sim.nest) return;
    const World& w = *sim.world;
    const Nest& nest = *sim.nest;
    const int id = nest.chamberMap[i];
    const bool planned = w.flags[i] & Flag::PLAN;
    if (!id && !planned) return;
    const int key = id;   // 0 = "tunnel"
    const auto it = lastCave_.find(key);
    const double last = it == lastCave_.end() ? -1e9 : double(it->second);
    if (sim.time.tick - last < HOUR_TICKS * 3) return;
    lastCave_[key] = sim.time.tick;
    const int x = i % w.W, y = i / w.W;
    const Chamber* c = id ? sim.nest->byId(id) : nullptr;
    const std::string where = c ? "the " + lowerName(c->type) : std::string("a tunnel");
    StoryOpts o;
    o.kind = StoryKind::Bad; o.icon = "rocks"; o.x = x; o.y = y;
    storyEvent(sim, "Cave-in in " + where + "!", o);
}

} // namespace ant
