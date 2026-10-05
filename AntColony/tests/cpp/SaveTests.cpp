// M5 gate: native saves round-trip byte for byte and the loaded game keeps running identically;
// web saves (.antsave from the browser version) import and keep playing.
#include "Test.h"

#include <cmath>
#include <format>
#include <map>

#include "core/Parallel.h"
#include "io/Gzip.h"
#include "io/Save.h"
#include "io/SaveContainer.h"
#include "sim/Colony.h"
#include "sim/Creatures.h"
#include "sim/Events.h"
#include "sim/Nest.h"
#include "sim/Plants.h"
#include "sim/Sim.h"
#include "sim/World.h"

using namespace ant;

namespace {

std::unique_ptr<Sim> makeSim(const std::string& seed, uint32_t salt) {
    SimOptions o;
    o.seed = seed;
    o.randState = std::array<uint32_t, 4>{11 + salt, 22, 33, 44};
    o.fastState = std::array<uint32_t, 4>{55, 66 + salt, 77, 88};
    o.startSeason = 1;
    return std::make_unique<Sim>(o);
}

void run(Sim& sim, int ticks) {
    for (int t = 0; t < ticks; t++) { sim.tick(); sim.outbox.clear(); }
}

// Reports where two snapshots differ (first few JSON paths, or the first differing grid byte).
bool sameSnapshot(const io::Snapshot& a, const io::Snapshot& b, const char* what) {
    bool same = true;
    if (a.json != b.json) {
        same = false;
        const auto ja = nlohmann::json::parse(a.json), jb = nlohmann::json::parse(b.json);
        const auto d = nlohmann::json::diff(ja, jb);
        int k = 0;
        for (const auto& op : d) {
            if (k++ >= 6) break;
            test::note(std::format("{}: json differs at {} ({})", what, op["path"].get<std::string>(), op["op"].get<std::string>()));
        }
    }
    if (a.bin != b.bin) {
        same = false;
        size_t i = 0;
        while (i < a.bin.size() && i < b.bin.size() && a.bin[i] == b.bin[i]) i++;
        test::note(std::format("{}: binary differs at byte {} of {} / {}", what, i, a.bin.size(), b.bin.size()));
    }
    return same;
}

} // namespace

TEST(save, gzip_container) {
    const std::string json = R"({"v":2,"hello":"wörld"})";
    std::vector<uint8_t> bin(5000);
    for (size_t i = 0; i < bin.size(); i++) bin[i] = uint8_t(i * 7 % 13);
    const auto packed = io::packSave(json, bin);
    CHECK(io::isGzip(packed.data(), packed.size()));
    CHECK(packed == io::packSave(json, bin));   // deterministic bytes
    const io::SaveBlob b = io::unpackSave(packed);
    CHECK_EQ(b.json, json);
    CHECK(b.bin == bin);
    bool threw = false;
    try { io::unpackSave(std::vector<uint8_t>(packed.begin(), packed.begin() + 40)); } catch (const std::exception&) { threw = true; }
    CHECK(threw);
}

TEST(save, round_trip_is_identical) {
    for (uint32_t run_ = 0; run_ < 2; run_++) {
        auto a = makeSim("SAVE-ROUNDTRIP", run_);
        run(*a, DAY_TICKS + 1234);
        // something going on: a raid in progress (raiders carry brood ids, ants fight)
        if (run_ == 1) { a->events->raid(); run(*a, 150); }
        const io::Snapshot s1 = io::snapshot(*a);
        const size_t creaturesAtSave = a->creatures->list.size();
        const auto bytes = io::encode(s1);
        io::LoadResult r = io::load(bytes);
        CHECK_EQ(r.version, 2);
        Sim& b = *r.sim;
        const io::Snapshot s2 = io::snapshot(b);
        CHECK(sameSnapshot(s1, s2, "after load"));
        CHECK(io::encode(s2) == bytes);
        // and both keep running in lockstep
        run(*a, 3000);
        run(b, 3000);
        const io::Snapshot t1 = io::snapshot(*a), t2 = io::snapshot(b);
        CHECK(sameSnapshot(t1, t2, "3000 ticks later"));
        test::note(std::format("run {}: day {}, {} ants, {} creatures when saved, save {} KB (json {} KB)", run_, a->dayNumber(), a->colony->population(),
                               creaturesAtSave, bytes.size() / 1024, s1.json.size() / 1024));
        CHECK(b.world->guardsIntact());
    }
}

TEST(save, info_json) {
    io::SaveInfo i;
    i.day = 12; i.ants = 99; i.biome = "Meadow"; i.species = "Black garden ant"; i.seed = "AB12C-DE34F"; i.when = 1759660000000;
    io::SaveInfo o;
    CHECK(io::infoFromJson(io::infoToJson(i), o));
    CHECK_EQ(o.day, 12); CHECK_EQ(o.ants, 99); CHECK_EQ(o.species, i.species); CHECK_EQ(o.when, i.when);
    CHECK(!io::infoFromJson("not json", o));
}

TEST(save, emoji_icons) {
    CHECK_EQ(io::iconForEmoji("🐛", "A centipede has invaded the nest!"), std::string("centipede"));
    CHECK_EQ(io::iconForEmoji("🐛", "A caterpillar dropped from the leaves."), std::string("caterpillar"));
    CHECK_EQ(io::iconForEmoji("🛡\xEF\xB8\x8F"), std::string("shield"));
    CHECK_EQ(io::iconForEmoji("🦄"), std::string());
}

// Imports a web save and checks it is sane and keeps playing for a day.
static void checkWebImport(const std::filesystem::path& p) {
    const auto bytes = io::readFile(p);
    io::LoadResult r = io::load(bytes);
    CHECK_EQ(r.version, 1);
    Sim& sim = *r.sim;
    for (const auto& n : r.notes) test::note("import: " + n);
    int unknownIcons = 0;
    for (const auto& e : sim.chronicle) if (e.icon == "dot" && e.text.size() > 0) unknownIcons++;
    const int pop0 = sim.colony->population();
    test::note(std::format("{}: day {} {} {} | {} ants, {} brood, {} chambers, {} chronicle lines, nest {:.0f}%, food {}", p.filename().string(),
                           sim.dayNumber(), sim.biomeKey, sim.speciesKey, pop0, sim.colony->brood.size(), sim.nest->chambers.size(),
                           sim.chronicle.size(), sim.nest->pct * 100, sim.colony->foodUnits));
    CHECK(pop0 > 0);
    CHECK(sim.colony->queen != nullptr);
    CHECK(sim.world->guardsIntact());
    // every brood an ant carries exists
    for (const auto& a : sim.colony->ants) if (a->carry == Carry::BROOD) CHECK(sim.colony->broodById(a->carryRef) != nullptr);
    // re-saving natively and loading again gives the same state
    const io::Snapshot s1 = io::snapshot(sim);
    io::LoadResult again = io::load(io::encode(s1));
    CHECK(sameSnapshot(s1, io::snapshot(*again.sim), "native re-save of the import"));
    // a day of play
    int stories = 0;
    for (int t = 0; t < DAY_TICKS; t++) {
        sim.tick();
        for (const auto& ev : sim.outbox) if (ev.kind == SimEvent::Kind::Story) stories++;
        sim.outbox.clear();
    }
    bool finite = true;
    for (const auto& a : sim.colony->ants) if (!std::isfinite(a->hp) || !std::isfinite(a->age)) finite = false;
    test::note(std::format("after one more day: {} ants, {} new story lines, day {}", sim.colony->population(), stories, sim.dayNumber()));
    CHECK(finite);
    CHECK(sim.world->guardsIntact());
    CHECK(sim.colony->population() > pop0 / 3);
}

// tests/fixtures/web-v1-meadow.antsave was exported by the web version (seed WEBFIX-MEADOW1, meadow,
// summer, 12000 ticks). The expected values are what the web version's own Save.unpack() restored.
TEST(import, web_fixture) {
    const auto p = test::testsDir() / "fixtures" / "web-v1-meadow.antsave";
    if (!std::filesystem::exists(p)) { test::note("fixture missing: " + p.string()); CHECK(false); return; }
    {
        io::LoadResult r = io::load(io::readFile(p));
        const Sim& s = *r.sim;
        uint32_t shade = 2166136261u;
        for (int i = 0; i < s.world->N; i++) { shade ^= s.world->shade[i]; shade *= 16777619u; }
        int flora = 0;
        for (uint32_t c : s.plants->flora) if (c) flora++;
        const Nest& n = *s.nest;
        CHECK_EQ(test::hex8(shade), std::string("0c30db51"));
        CHECK_EQ(flora, 11471);
        CHECK_EQ(int(s.plants->list.size()), 280);
        CHECK_EQ(n.dug, 465); CHECK_EQ(n.totalPlan, 606); CHECK_EQ(int(n.planned.size()), 606); CHECK_EQ(n.maxDepth, 53);
        CHECK_EQ(int(n.frontier.size()), 15); CHECK_EQ(int(n.workCells.size()), 15);
        CHECK(std::fabs(n.pct - 0.7673267326732673) < 1e-12);
        std::string caps;
        for (const auto& c : n.chambers) caps += std::format("{}/{} ", c->cap, c->floorY);
        CHECK_EQ(caps, std::string("63/206 63/210 70/232 "));
        CHECK_EQ(s.colony->foodUnits, 16); CHECK_EQ(int(s.colony->foodCells.size()), 4); CHECK_EQ(s.colony->population(), 25);
        CHECK(s.colony->queen && s.colony->queen->id == 1);
    }
    checkWebImport(p);
}

TEST(import, local_user_saves) {
    const auto dir = test::testsDir() / "fixtures" / "local";
    int n = 0;
    if (std::filesystem::exists(dir))
        for (const auto& e : std::filesystem::directory_iterator(dir))
            if (e.path().extension() == ".antsave") { checkWebImport(e.path()); n++; }
    if (!n) test::note("no local saves in tests/fixtures/local (skipped)");
}

// Behaviour fingerprint: the complete state of a fixed world after 3000 ticks. Optimisations must
// leave it unchanged (a deliberate behaviour change updates the expected value).
static std::string fingerprint(int threads) {
    parallel::setThreads(threads);
    auto sim = makeSim("FINGERPRINT", 7);
    run(*sim, 3000);
    const io::Snapshot s = io::snapshot(*sim);
    parallel::setThreads(0);
    uint64_t h = 1469598103934665603ull;
    for (char c : s.json) { h ^= uint8_t(c); h *= 1099511628211ull; }
    for (uint8_t c : s.bin) { h ^= c; h *= 1099511628211ull; }
    test::note(std::format("{} thread(s): fingerprint {:016x} ({} ants, day {})", threads, h, sim->colony->population(), sim->dayNumber()));
    return std::format("{:016x}", h);
}

// Also: the same on one thread and on many (parallel work must not change the outcome).
TEST(save, behaviour_fingerprint) {
    const std::string one = fingerprint(1), many = fingerprint(8);
    CHECK_EQ(one, many);
    CHECK_EQ(one, std::string("aa6362a8495b82e0"));
}
