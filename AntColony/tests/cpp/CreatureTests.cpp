// M4 gate: every kind of visitor leaves (or dies) again, raids resolve, random events and the
// story keeper produce chronicle entries, and the random-events switch works.
#include "Test.h"

#include <algorithm>
#include <format>
#include <map>

#include "gfx/IconArt.h"
#include "sim/Colony.h"
#include "sim/Creatures.h"
#include "sim/Events.h"
#include "sim/Nest.h"
#include "sim/Sim.h"
#include "sim/Story.h"
#include "sim/World.h"

using namespace ant;

namespace {

std::unique_ptr<Sim> makeSim(uint32_t salt, const std::string& biome = "meadow") {
    SimOptions o;
    o.seed = "CREATURE-1";
    o.biome = biome;
    o.randState = std::array<uint32_t, 4>{17 + salt, 29, 31, 37};
    o.fastState = std::array<uint32_t, 4>{41, 43 + salt, 47, 53};
    auto sim = std::make_unique<Sim>(o);
    sim->events->enabled = false;   // only the visitor under test
    return sim;
}

struct Outcome { int ticks = 0; bool gone = false; int antsLost = 0; std::vector<std::string> stories; };

// Run until the creature with this id is gone (dead or walked off the map) or the limit is hit.
Outcome follow(Sim& sim, int id, int limit) {
    Outcome out;
    const int died0 = sim.colony->stats.died;
    for (int t = 0; t < limit; t++) {
        sim.tick();
        for (const SimEvent& ev : sim.outbox) if (ev.kind == SimEvent::Kind::Story) out.stories.push_back(ev.entry.text);
        sim.outbox.clear();
        const Creature* c = sim.creatures->byId(id);
        if (!c || !c->alive) { out.ticks = t + 1; out.gone = true; break; }
        out.ticks = t + 1;
    }
    out.antsLost = sim.colony->stats.died - died0;
    return out;
}

bool anyStory(const Outcome& o, const char* part) {
    return std::any_of(o.stories.begin(), o.stories.end(), [&](const std::string& s) { return s.find(part) != std::string::npos; });
}

int lastId(const Sim& sim) { return sim.creatures->list.empty() ? 0 : sim.creatures->list.back().id; }

} // namespace

TEST(creatures, spider_hunts_then_leaves) {
    for (uint32_t run = 0; run < 3; run++) {
        auto sim = makeSim(run);
        sim->events->spider();
        const int id = lastId(*sim);
        const Outcome o = follow(*sim, id, 2 * DAY_TICKS);
        test::note(std::format("run {}: gone after {} ticks ({:.2f} days), {} ants lost", run, o.ticks, double(o.ticks) / DAY_TICKS, o.antsLost));
        CHECK(o.gone);
        CHECK(anyStory(o, "spider is leaving") || anyStory(o, "took down a wolf spider"));
    }
}

TEST(creatures, centipede_invades_then_leaves) {
    for (uint32_t run = 0; run < 3; run++) {
        auto sim = makeSim(run);
        sim->events->centipede();
        const int id = lastId(*sim);
        const Outcome o = follow(*sim, id, 2 * DAY_TICKS);
        test::note(std::format("run {}: gone after {} ticks ({:.2f} days), {} ants lost", run, o.ticks, double(o.ticks) / DAY_TICKS, o.antsLost));
        CHECK(o.gone);
    }
}

TEST(creatures, mole_tunnels_through_and_leaves) {
    for (uint32_t run = 0; run < 2; run++) {
        auto sim = makeSim(run);
        int airBefore = 0;
        for (int i = 0; i < sim->world->N; i++) if (sim->world->mat[i] == M::AIR && sim->world->bg[i]) airBefore++;
        sim->events->mole();
        const int id = lastId(*sim);
        const Outcome o = follow(*sim, id, 4 * DAY_TICKS);
        int airAfter = 0;
        for (int i = 0; i < sim->world->N; i++) if (sim->world->mat[i] == M::AIR && sim->world->bg[i]) airAfter++;
        test::note(std::format("run {}: gone after {:.2f} days, tunnel cells {} -> {}, {} ants lost", run, double(o.ticks) / DAY_TICKS, airBefore, airAfter, o.antsLost));
        CHECK(o.gone);
        CHECK(airAfter > airBefore + 1000);   // it dug a long tunnel
    }
}

TEST(creatures, bird_passes_and_leaves) {
    auto sim = makeSim(0);
    // daytime with ants outside: let the colony forage for a while first
    for (int t = 0; t < DAY_TICKS / 6; t++) { sim->tick(); sim->outbox.clear(); }
    sim->events->bird();
    const int id = lastId(*sim);
    const Outcome o = follow(*sim, id, DAY_TICKS);
    test::note(std::format("gone after {} ticks, {} ants lost", o.ticks, o.antsLost));
    CHECK(o.gone);
}

TEST(creatures, worms_are_eaten_or_dry_out) {
    auto sim = makeSim(1);
    for (int t = 0; t < DAY_TICKS / 6; t++) { sim->tick(); sim->outbox.clear(); }
    const int first = sim->creatures->nextId;
    sim->events->worms();
    const int last = sim->creatures->nextId - 1;
    int done = 0, eaten = 0, dried = 0, t = 0;
    for (; t < 2 * DAY_TICKS && done < last - first + 1; t++) {
        sim->tick();
        for (const SimEvent& ev : sim->outbox) {
            if (ev.kind != SimEvent::Kind::Story) continue;
            if (ev.entry.text.find("killed an earthworm") != std::string::npos) eaten++;
            if (ev.entry.text.find("dried out") != std::string::npos) dried++;
        }
        sim->outbox.clear();
        done = 0;
        for (int id = first; id <= last; id++) {
            const Creature* c = sim->creatures->byId(id);
            if (!c || !c->alive) done++;
        }
    }
    test::note(std::format("{} worms: all gone after {:.2f} days ({} eaten by ants, {} dried out)", last - first + 1, double(t) / DAY_TICKS, eaten, dried));
    CHECK_EQ(done, last - first + 1);
}

TEST(creatures, raid_resolves) {
    for (uint32_t run = 0; run < 3; run++) {
        auto sim = makeSim(run);
        sim->events->raid();
        int raiders = 0;
        for (const Creature& c : sim->creatures->list) if (c.type == CreatureType::Raider) raiders++;
        CHECK(sim->creatures->raidActive);
        int t = 0;
        std::string ending;
        const int died0 = sim->colony->stats.died;
        for (; t < 3 * DAY_TICKS && sim->creatures->raidActive; t++) {
            sim->tick();
            for (const SimEvent& ev : sim->outbox)
                if (ev.kind == SimEvent::Kind::Story && (ev.entry.text.find("raid is over") != std::string::npos || ev.entry.text.find("withdrawn") != std::string::npos))
                    ending = ev.entry.text;
            sim->outbox.clear();
        }
        const int stolen = sim->colony->stats.causes.count("brood stolen") ? sim->colony->stats.causes.at("brood stolen") : 0;
        test::note(std::format("run {}: {} raiders, over after {:.2f} days, {} ants lost, {} brood stolen: \"{}\"", run, raiders, double(t) / DAY_TICKS,
                               sim->colony->stats.died - died0, stolen, ending));
        CHECK(!sim->creatures->raidActive);
        CHECK(!ending.empty());
    }
}

TEST(story, events_and_story_fire_over_a_week) {
    SimOptions o;
    o.seed = "STORY-1";
    o.biome = "meadow";
    o.randState = std::array<uint32_t, 4>{2, 7, 1, 8};
    o.fastState = std::array<uint32_t, 4>{2, 8, 1, 8};
    o.startSeason = 1;   // summer: the busiest season for events
    Sim sim(o);
    std::map<std::string, int> icons;
    int stories = 0, banners = 0;
    for (int t = 0; t < 7 * DAY_TICKS; t++) {
        sim.tick();
        for (const SimEvent& ev : sim.outbox) {
            if (ev.kind == SimEvent::Kind::Story) { stories++; icons[ev.entry.icon]++; }
            if (ev.kind == SimEvent::Kind::Banner) banners++;
        }
        sim.outbox.clear();
    }
    std::string kinds;
    for (const auto& [k, n] : icons) kinds += std::format("{}:{} ", k, n);
    int visitors = 0;
    for (const Creature& c : sim.creatures->list) (void)c, visitors++;
    test::note(std::format("7 summer days: {} story lines, {} banners, chronicle {} entries, pop {} | {}", stories, banners, sim.chronicle.size(),
                           sim.colony->population(), kinds));
    CHECK(stories >= 10);
    CHECK(icons.size() >= 3);                       // several different kinds of happenings
    CHECK_EQ(int(sim.chronicle.size()), std::min(stories, 500));
    CHECK(sim.world->guardsIntact());
}

TEST(story, random_events_switch) {
    for (bool on : {true, false}) {
        SimOptions o;
        o.seed = "STORY-1";
        o.biome = "meadow";
        o.randState = std::array<uint32_t, 4>{2, 7, 1, 8};
        o.fastState = std::array<uint32_t, 4>{2, 8, 1, 8};
        o.startSeason = 1;
        Sim sim(o);
        sim.events->enabled = on;
        int deadInsects = 0;
        for (int t = 0; t < 3 * DAY_TICKS; t++) {
            sim.tick();
            for (const SimEvent& ev : sim.outbox)
                if (ev.kind == SimEvent::Kind::Story && ev.entry.text.rfind("A dead ", 0) == 0) deadInsects++;
            sim.outbox.clear();
        }
        test::note(std::format("random events {}: {} dead insects in 3 days", on ? "on" : "off", deadInsects));
        if (on) CHECK(deadInsects >= 1);
        else CHECK_EQ(deadInsects, 0);
    }
}

TEST(story, icons_are_well_formed_and_complete) {
    for (const std::string& p : iconProblems()) test::note(p);
    CHECK(iconProblems().empty());
    // every icon the sim can put on a story line exists
    for (const char* id : {"dot", "lightning", "queen", "upgrade", "barrier", "door", "grave", "wings", "food", "worm", "swords", "spider",
                           "centipede", "mole", "beetle", "caterpillar", "fly", "moth", "cricket", "apple", "fire", "desert", "snowflake",
                           "acorn", "wind", "party", "pickaxe", "wave", "leaf", "drop", "rocks", "hourglass", "shield", "hatch", "brood",
                           "granary", "midden", "gallery"}) {
        if (!iconExists(id)) test::note(std::string("missing icon ") + id);
        CHECK(iconExists(id));
    }
}
