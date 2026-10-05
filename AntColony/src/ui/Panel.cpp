// Side panel: Colony, Story, Manage, Upgrades, World and Game tabs (ui.js renderPanel + tab_*),
// without the World tab's god weather/event buttons. Layout follows style.css (.pbody, h3, h4,
// .grid, .slider, .check, .row, .btn, .upg, .chlist, .chron, .help).
#include <algorithm>
#include <cmath>
#include <format>

#include "app/Game.h"
#include "core/JsMath.h"
#include "sim/Colony.h"
#include "sim/Commands.h"
#include "sim/Creatures.h"
#include "sim/Data.h"
#include "sim/Events.h"
#include "sim/Nest.h"
#include "sim/Physics.h"
#include "sim/Sim.h"
#include "sim/Weather.h"
#include "sim/World.h"
#include "ui/GameUi.h"

namespace ant::ui {

namespace {

const TextStyle kBody{Face::Sans, 13, theme::ink};
const TextStyle kMuted{Face::Sans, 12, theme::muted};

std::string pct(double v) { return std::format("{}%", int(js::round(v * 100))); }

// Places buttons left to right with a 6px gap, wrapping like .row.wrap; returns the rects.
std::vector<Rect> flowRow(float x, float y, float w, const std::vector<float>& widths, float h, float* outH) {
    std::vector<Rect> out;
    float cx = x, cy = y;
    for (float bw : widths) {
        if (cx > x && cx + bw > x + w + 0.5f) { cx = x; cy += h + 6; }
        out.push_back({cx, cy, bw, h});
        cx += bw + 6;
    }
    if (outH) *outH = widths.empty() ? 0 : cy + h - y;
    return out;
}

} // namespace

// ---- building blocks -------------------------------------------------------------------------------

void GameUi::h3(Flow& f, const std::string& text) {
    const TextStyle st{Face::Serif, 17, theme::ink};
    const float t = f.at(6);
    p_.text(st, f.x, t, text, 20);
    f.done(t, 20, 2);
}

void GameUi::h4(Flow& f, const std::string& text) {
    const TextStyle st{Face::Serif, 12, theme::muted, 2};
    std::string up = text;
    for (auto& c : up) c = char(std::toupper(static_cast<unsigned char>(c)));
    const float t = f.at(14);
    p_.text(st, f.x, t, up, 14);
    f.done(t, 14, 6);
}

void GameUi::muted(Flow& f, const std::string& text) {
    RichText rt;
    rt.layout(p_, kMuted, text, f.w, 16);
    const float t = f.at(0);
    rt.draw(p_, f.x, t);
    f.done(t, rt.height, 0);
}

void GameUi::statGrid(Flow& f, const std::vector<std::pair<std::string, std::string>>& rows) {
    const TextStyle k{Face::Sans, 13, theme::muted};
    const float t = f.at(8);
    float y = t;
    for (const auto& [key, v] : rows) {
        p_.text(k, f.x, y, key, 17);
        p_.text(kBody, f.x + f.w - p_.width(kBody, v), y, v, 17);
        y += 19;
    }
    f.done(t, rows.empty() ? 0 : y - t - 2, 0);
}

bool GameUi::check(Flow& f, const char* id, bool& value, const std::string& label) {
    const float t = f.at(10);
    const bool changed = ui_.checkbox(makeId(id), f.x, t, value, label);
    f.done(t, 19, 10);
    return changed;
}

// ---- panel frame -----------------------------------------------------------------------------------

void GameUi::panel() {
    ui_.layer(Layer::Panel);
    const Rect r{ui_.viewW - 14 - 360, 150, 360, std::max(120.f, ui_.viewH - 150 - 90)};
    ui_.region("panel", r);
    p_.shadow(r, 8, 4, 18, theme::rgba(0, 0, 0, 0.3f));
    p_.box(r, 8, theme::card, theme::cardLine);
    // tab bar (clipped to the card's rounded top corners)
    const Rect bar{r.x + 1, r.y + 1, 358, 39};
    p_.roundRect({bar.x, bar.y, bar.w, 20}, 7, theme::tabBar);
    p_.rect({bar.x, bar.y + 8, bar.w, bar.h - 8}, theme::tabBar);
    p_.rect({bar.x, bar.b(), bar.w, 1}, theme::cardLine);
    static const char* NAMES[] = {"Colony", "Story", "Manage", "Upgrades", "World", "Game"};
    const TextStyle tabSt{Face::Serif, 13, theme::muted};
    // flex: 1 1 0 with each tab at least as wide as its text (+8 padding)
    float minW[6], w[6];
    bool fixedW[6] = {};
    for (int k = 0; k < 6; k++) minW[k] = p_.width(tabSt, NAMES[k]) + 8;
    const float avail = bar.w - 34;
    for (bool again = true; again;) {
        again = false;
        float used = 0;
        int free = 0;
        for (int k = 0; k < 6; k++) { if (fixedW[k]) used += minW[k]; else free++; }
        const float share = free ? (avail - used) / free : 0;
        for (int k = 0; k < 6; k++)
            if (!fixedW[k] && minW[k] > share) { fixedW[k] = true; again = true; }
        if (!again) for (int k = 0; k < 6; k++) w[k] = fixedW[k] ? minW[k] : share;
    }
    float x = bar.x;
    for (int k = 0; k < 6; k++) {
        const Rect tr{x, bar.y, w[k], 39};
        const bool on = int(tab) == k;
        if (on) {
            p_.rect(tr, theme::card);
            p_.rect({tr.x, tr.b() - 2, tr.w, 2}, theme::accent);
        }
        TextStyle st = tabSt;
        if (on) st.color = theme::ink;
        p_.text(st, std::round(tr.x + (tr.w - p_.width(st, NAMES[k])) / 2), tr.y + 12, NAMES[k], 15);
        if (ui_.clicked(makeId("tab", k), tr)) tab = Tab(k);
        x += w[k];
    }
    {
        const Rect xr{x, bar.y, 34, 39};
        const TextStyle xs{Face::Serif, 18, theme::muted};
        p_.text(xs, std::round(xr.x + (34 - p_.width(xs, "×")) / 2), xr.y + 9, "×", 21);
        if (ui_.clicked(makeId("tabClose"), xr)) { panelOpen = false; return; }
    }
    // body
    const Rect view{r.x + 1, bar.b() + 1, 358, r.b() - 1 - (bar.b() + 1)};
    const Id sid = makeId("pbody", int(tab));
    const float scroll = ui_.beginScroll(sid, view);
    Flow f;
    f.x = view.x + 14;
    f.w = 330;
    f.y = view.y + 10 - scroll;
    switch (tab) {
        case Tab::Colony: tabColony(f); break;
        case Tab::Story: tabStory(f, view.y, view.b()); break;
        case Tab::Manage: tabManage(f); break;
        case Tab::Upgrades: tabUpgrades(f); break;
        case Tab::World: tabWorld(f); break;
        case Tab::Game: tabGame(f); break;
    }
    ui_.endScroll(sid, f.y + f.mb + 16 - (view.y - scroll));
    ui_.layer(Layer::Hud);
}

// ---- Colony --------------------------------------------------------------------------------------------

void GameUi::tabColony(Flow& f) {
    Sim& sim = *game_.sim();
    const Colony& col = *sim.colony;
    const Nest& nest = *sim.nest;
    int byCaste[size_t(Caste::Count)] = {}, stages[3] = {}, broodAlive = 0;
    for (const auto& a : col.ants) if (a->alive) byCaste[size_t(a->caste)]++;
    for (const auto& b : col.brood) if (b->alive) { stages[std::min<int>(b->stage, 2)]++; broodAlive++; }
    h3(f, sim.species->name);
    muted(f, sim.species->latin + " — " + sim.species->blurb);
    const Ant* q = col.queen;
    statGrid(f, {
        {"Workers", std::to_string(byCaste[size_t(Caste::Worker)])},
        {"Soldiers", std::to_string(byCaste[size_t(Caste::Soldier)])},
        {"Queen", q ? std::format("{}% hp", int(js::round(q->hp / q->maxHp * 100))) : "none"},
        {"Winged", std::to_string(byCaste[size_t(Caste::Male)] + byCaste[size_t(Caste::Princess)])},
        {"Eggs", std::to_string(stages[0])}, {"Larvae", std::to_string(stages[1])}, {"Pupae", std::to_string(stages[2])},
        {"Food stored", std::format("{} ({} items)", col.foodUnits, col.foodCells.size())},
        {"Hungry larvae", std::to_string(col.hungryLarvae)},
        {"Chambers", std::to_string(nest.chambers.size())},
        {"Entrances", std::to_string(nest.entrances.size())},
        {"Nest depth", std::format("{:.1f} cm", nest.maxDepth / 10.0)},
        {"Born", std::to_string(col.stats.born)}, {"Died", std::to_string(col.stats.died)},
        {"Peak population", std::to_string(col.stats.peak)}, {"Food brought in", std::to_string(col.stats.foodIn)},
    });
    h4(f, "Who does what");
    // task bar + legend
    struct TaskColor { Task t; const char* key; uint32_t c; };
    static const TaskColor TC[] = {{Task::Nurse, "nurse", 0xe9dcb8}, {Task::Dig, "dig", 0xa0764c}, {Task::Trash, "trash", 0x8a8f6a},
                                   {Task::Defend, "defend", 0xb5473a}, {Task::Scout, "scout", 0x9bc36b}, {Task::Forage, "forage", 0x6d9a4a},
                                   {Task::Rest, "rest", 0xc9bfae}};
    int total = 0;
    for (int n : col.taskCounts) total += n;
    if (total <= 0) total = 1;
    {
        const float t = f.at(0);
        const Rect bar{f.x, t, f.w, 12};
        p_.box(bar, 3, sf::Color::Transparent, theme::cardLine);
        p_.pushClip(bar.inset(1));
        float bx = bar.x + 1;
        for (const auto& tc : TC) {
            const int n = col.taskCounts[size_t(tc.t)];
            if (!n) continue;
            const float sw = (bar.w - 2) * float(n) / float(total);
            p_.rect({bx, bar.y + 1, sw, 10}, theme::hex(tc.c));
            bx += sw;
        }
        p_.popClip();
        f.done(t, 12, 0);
    }
    {
        const TextStyle st{Face::Sans, 11, theme::muted};
        std::vector<float> widths;
        std::vector<std::pair<const TaskColor*, std::string>> items;
        for (const auto& tc : TC) {
            const int n = col.taskCounts[size_t(tc.t)];
            if (!n) continue;
            items.push_back({&tc, std::format("{} {}", tc.key, n)});
            widths.push_back(13 + p_.width(st, items.back().second));
        }
        const float t = f.at(5);
        float x = f.x, y = t;
        for (size_t k = 0; k < items.size(); k++) {
            if (x > f.x && x + widths[k] > f.x + f.w) { x = f.x; y += 15 + 4; }
            p_.roundRect({x, y + 4, 9, 9}, 2, theme::hex(items[k].first->c));
            p_.text(st, x + 13, y, items[k].second, 15);
            x += widths[k] + 10;
        }
        f.done(t, items.empty() ? 0 : y + 15 - t, 0);
    }
    h4(f, "History");
    {
        const float t = f.at(0);
        graph({f.x, t, f.w, 110});
        f.done(t, 110 + 3, 0);   // (an inline canvas: its line box adds the font's descent)
    }
    {
        const TextStyle st{Face::Sans, 11, theme::muted};
        const float t = f.at(5);
        float x = f.x;
        const std::pair<const char*, uint32_t> L[] = {{"ants", 0x3b3026}, {"brood", 0xd8c69a}, {"food", 0x6d9a4a}};
        for (const auto& [name, c] : L) {
            p_.roundRect({x, t + 4, 9, 9}, 2, theme::hex(c));
            x += 13 + p_.text(st, x + 13, t, name, 15) + 10;
        }
        f.done(t, 15, 0);
    }
    std::vector<std::pair<std::string, int>> causes(col.stats.causes.begin(), col.stats.causes.end());
    std::stable_sort(causes.begin(), causes.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    if (causes.size() > 8) causes.resize(8);
    if (!causes.empty()) {
        h4(f, "Causes of death");
        std::vector<std::pair<std::string, std::string>> rows;
        for (const auto& [k, v] : causes) rows.push_back({k, std::to_string(v)});
        statGrid(f, rows);
    }
}

// The History canvas (300x110, stretched to the panel width).
void GameUi::graph(const Rect& r) {
    Sim& sim = *game_.sim();
    const Colony& col = *sim.colony;
    p_.box(r, 4, theme::upgBg, theme::cardLine);
    std::vector<DayRecord> hist = col.history;
    int brood = 0;
    for (const auto& b : col.brood) if (b->alive) brood++;
    hist.push_back({sim.dayNumber(), col.population(), brood, col.foodUnits, 0});
    const Rect c = r.inset(1);
    const float sx = c.w / 300.f, sy = c.h / 110.f;
    if (hist.size() < 2) {
        p_.text({Face::Serif, 12, theme::hex(0x8a7d6b)}, c.x + 10 * sx, c.y + 55 * sy - 11, "Data appears after the first day.", 14);
        return;
    }
    int maxA = 10, maxF = 10;
    for (const auto& d : hist) { maxA = std::max({maxA, d.ants, d.brood}); maxF = std::max(maxF, d.food); }
    for (int k = 1; k < 4; k++) p_.rect({c.x, c.y + std::round(k * 110 / 4.f * sy), c.w, 1}, theme::hex(0xe2d6bf));
    const size_t n = hist.size();
    auto line = [&](auto value, int mx, uint32_t color) {
        std::vector<sf::Vector2f> pts;
        for (size_t k = 0; k < n; k++) {
            const float X = 4 + float(k) / float(n - 1) * (300 - 8);
            const float Y = 110 - 6 - float(value(hist[k])) / float(mx) * (110 - 14);
            pts.push_back({c.x + X * sx, c.y + Y * sy});
        }
        p_.polyline(pts, 2, theme::hex(color));
    };
    line([](const DayRecord& d) { return d.food; }, maxF, 0x6d9a4a);
    line([](const DayRecord& d) { return d.brood; }, maxA, 0xd8c69a);
    line([](const DayRecord& d) { return d.ants; }, maxA, 0x3b3026);
    p_.text({Face::Sans, 10, theme::hex(0x6b5d4c)}, c.x + 6 * sx, c.y + 12 * sy - 10, std::format("max {} ants", maxA), 13);
}

// ---- Story ---------------------------------------------------------------------------------------------

void GameUi::tabStory(Flow& f, float viewTop, float viewBottom) {
    Sim& sim = *game_.sim();
    const auto& list = sim.chronicle;
    h3(f, "Colony chronicle");
    muted(f, std::format("Everything notable that has happened in this world. Click an entry with {{icon:pin}} to look at it. {} entries.", list.size()));
    {
        static const std::pair<const char*, const char*> FILTERS[] = {{"all", "All"}, {"bad", "Dangers"}, {"good", "Triumphs"}, {"major", "Big moments"}};
        std::vector<float> widths;
        for (const auto& fl : FILTERS) widths.push_back(Context::buttonWidth(p_, fl.second, Btn::Small));
        const float t = f.at(6);
        float h = 0;
        const auto rects = flowRow(f.x, t, f.w, widths, 24, &h);
        for (size_t k = 0; k < rects.size(); k++)
            if (ui_.button(makeId("filter", int64_t(k)), rects[k], FILTERS[k].second, Btn::Small, storyFilter_ == FILTERS[k].first)) storyFilter_ = FILTERS[k].first;
        f.done(t, h, 6);
    }
    // row layout cache: each entry's line count at this width (entries never change once written)
    const TextStyle textSt{Face::Sans, 12.5f, theme::ink}, majorSt{Face::SansSemi, 12.5f, theme::ink};
    const float lineH = 16.875f;
    const float textW = 330 - 3 - 8 - 40 - 20 - 12 - 16;
    const std::string key = list.empty() ? "" : std::format("{}|{}|{}", list.front().day, list.front().clock, list.front().text);
    if (key != chronKey_ || chronLines_.size() > list.size()) { chronLines_.clear(); chronKey_ = key; }
    while (chronLines_.size() < list.size()) {
        const ChronicleEntry& e = list[chronLines_.size()];
        RichText rt;
        rt.layout(p_, e.major ? majorSt : textSt, e.text, textW, lineH);
        chronLines_.push_back(std::max(1, rt.lines));
    }
    const float t = f.at(8);
    float y = t;
    std::optional<int> lastDay;
    int shown = 0;
    const TextStyle daySt{Face::Serif, 12, theme::muted, 2}, timeSt{Face::Sans, 12.5f, theme::muted};
    float mb = 0;   // margin after the last day header
    for (size_t k = list.size(); k-- > 0;) {
        const ChronicleEntry& e = list[k];
        if (storyFilter_ == "bad" && e.kind != StoryKind::Bad) continue;
        if (storyFilter_ == "good" && e.kind != StoryKind::Good) continue;
        if (storyFilter_ == "major" && !e.major) continue;
        if (!lastDay || *lastDay != e.day) {
            y += std::max(mb, 10.f);
            if (y + 15 > viewTop && y < viewBottom) {
                p_.text(daySt, f.x, y, std::format("Day {}", e.day), 14);
                p_.rect({f.x, y + 14, f.w, 1}, theme::cardLine);
            }
            y += 15 + 2;
            mb = 0;
            lastDay = e.day;
        }
        const bool loc = e.x.has_value();
        const float h = 6 + chronLines_[k] * lineH;
        const Rect row{f.x, y, f.w, h};
        if (row.b() > viewTop && row.y < viewBottom) {
            const Id id = makeId("chron", int64_t(k));
            const bool hot = loc && ui_.hovered(row);
            if (hot) p_.roundRect(row, 4, theme::tabBar);
            if (e.kind == StoryKind::Bad || e.kind == StoryKind::Good) {
                p_.pushClip({row.x, row.y, 3, row.h});
                p_.roundRect(row, 4, e.kind == StoryKind::Bad ? theme::noteBad : theme::noteGood);
                p_.popClip();
            }
            const float cx = row.x + 3 + 4;
            p_.text(timeSt, cx, row.y + 3, e.clock, lineH);
            p_.icon(e.icon.empty() ? "dot" : e.icon, cx + 40 + 4, row.y + 3 + (lineH - 16) / 2, 16);
            RichText rt;
            rt.layout(p_, e.major ? majorSt : textSt, e.text, textW, lineH);
            rt.draw(p_, cx + 40 + 4 + 20 + 4, row.y + 3);
            if (loc) {
                const float a0 = p_.alpha;
                p_.alpha = a0 * 0.75f;
                p_.icon("pin", row.r() - 4 - 16, row.y + 3 + (lineH - 16) / 2, 16);
                p_.alpha = a0;
                if (ui_.clicked(id, row)) lookAt(*e.x, *e.y);
            }
        }
        y += h + 2;
        shown++;
    }
    if (!shown) {
        p_.text(kMuted, f.x, y, "Nothing yet. Give it time!", 16);
        y += 16;
    } else {
        y -= 2;
    }
    f.done(t, y - t, 0);
}

// ---- Manage --------------------------------------------------------------------------------------------

void GameUi::tabManage(Flow& f) {
    Sim& sim = *game_.sim();
    Colony& col = *sim.colony;
    Nest& nest = *sim.nest;
    h3(f, "Colony priorities");
    muted(f, "Ants pick jobs by age (young nurse, older dig, oldest forage). Shift the balance here.");
    auto slider = [&](const char* id, const std::string& label, double& value, double lo, double hi, double step) {
        const float t = f.at(8);
        const float rowH = 21;
        p_.text(kBody, f.x, t + (rowH - 17) / 2, label, 17);
        ui_.slider(makeId(id), {f.x + 118, t, f.w - 118 - 50, rowH}, value, lo, hi, step);
        const std::string v = pct(value);
        p_.text(kBody, f.x + f.w - p_.width(kBody, v), t + (rowH - 17) / 2, v, 17);
        f.done(t, rowH, 8);
    };
    slider("prio-forage", "Foraging", col.priority.forage, 0, 2, 0.05);
    slider("prio-dig", "Digging", col.priority.dig, 0, 2, 0.05);
    slider("prio-nurse", "Nursing", col.priority.nurse, 0, 2, 0.05);
    if (col.has(Up::Soldiers)) slider("soldiers", "Soldier share of new ants", col.soldierRatio, 0, 0.5, 0.01);
    h3(f, "Nest plan");
    bool autoPlan = nest.autoPlan;
    if (check(f, "autoplan", autoPlan, "Let the colony plan its own expansions")) cmd::setAutoPlan(sim, autoPlan);
    {
        const std::vector<std::string> labels = {"Expand now", "Toggle plan view (P)"};
        std::vector<float> widths;
        for (const auto& l : labels) widths.push_back(Context::buttonWidth(p_, l, Btn::Normal));
        const float t = f.at(6);
        float h = 0;
        const auto rects = flowRow(f.x, t, f.w, widths, 31, &h);
        if (ui_.button(makeId("expand"), rects[0], labels[0])) {
            cmd::expandNow(sim);
            notice("The colony plans a new expansion.");
        }
        if (ui_.button(makeId("planview"), rects[1], labels[1])) planLocked = !planView();
        f.done(t, h, 6);
    }
    if (col.has(Up::WeatherSense)) {
        const std::string l = nest.plugged ? "Reopen entrances" : "Plug entrances now";
        const float t = f.at(6);
        if (ui_.button(makeId("plug"), {f.x, t, Context::buttonWidth(p_, l, Btn::Normal), 31}, l)) cmd::setEntrancesPlugged(sim, !nest.plugged);
        f.done(t, 31, 6);
    }
    h3(f, "Chambers");
    {
        const float t = f.at(0);
        float y = t;
        const TextStyle mutedSt{Face::Sans, 12, theme::muted};
        for (const auto& c : nest.chambers) {
            int dug = 0;
            for (int i : c->cells) if (sim.world->mat[i] == M::AIR || sim.world->mat[i] == M::WATER) dug++;
            const ChamberTypeInfo& ti = chamberInfo(c->type);
            const Rect row{f.x, y, f.w, 23};
            if (ui_.rowClicked(makeId("chamber", c->id), row, theme::tabBar)) {
                Camera& cam = game_.renderer().cam;
                cam.x = c->cx;
                cam.y = c->cy;
                cam.clamp();
            }
            p_.box({row.x + 4, row.y + 3 + 5, 9, 9}, 4.5f, draw::hex(ti.color), theme::hex(0xa89574));
            float x = row.x + 4 + 9 + 6;
            x += p_.text(kBody, x, row.y + 3, ti.name, 17);
            const std::string extra = std::format(" {}% dug{}", int(js::round(c->cells.empty() ? 0.0 : double(dug) / c->cells.size() * 100)),
                                                  c->type == ChamberType::Food ? std::format(" · {} food", c->food) : std::string());
            p_.text(mutedSt, x, row.y + 4, extra, 16);
            y += 23 + 2;
        }
        f.done(t, nest.chambers.empty() ? 0 : y - 2 - t, 0);
    }
}

// ---- Upgrades ------------------------------------------------------------------------------------------

void GameUi::tabUpgrades(Flow& f) {
    Sim& sim = *game_.sim();
    Colony& col = *sim.colony;
    h3(f, "Colony upgrades");
    muted(f, std::format("Paid for with stored food. You have {} food and {} ants.", col.foodUnits, col.population()));
    const TextStyle nameSt{Face::Serif, 15, theme::ink}, descSt{Face::Sans, 12, theme::muted}, tagSt{Face::Sans, 11, theme::green};
    for (const UpgradeDef& u : upgradeDefs()) {
        const bool owned = col.has(u.id);
        const bool can = !owned && col.population() >= u.pop && col.foodUnits >= u.cost;
        const std::string req = col.population() < u.pop ? std::format("Needs {} ants", u.pop) : std::format("{} food", u.cost);
        RichText desc;
        desc.layout(p_, descSt, u.desc, f.w - 22, 16);
        const float h = 1 + 8 + 17 + 3 + desc.height + 6 + (owned ? 0 : 31) + 8 + 1;
        const float t = f.at(8);
        const Rect r{f.x, t, f.w, h};
        const float a0 = p_.alpha;
        if (owned) p_.alpha = a0 * 0.7f;
        p_.box(r, 6, theme::upgBg, theme::cardLine);
        const float x = r.x + 11;
        p_.text(nameSt, x, r.y + 9, u.name, 17);
        if (owned) {
            const std::string tag = "owned";
            const float tw = p_.width(tagSt, tag);
            const float tx = r.r() - 11 - tw;
            p_.text(tagSt, tx, r.y + 9 + 2, tag, 15);
            // the check mark (✓) drawn as a stroke
            const float cx = tx - 12, cy = r.y + 9 + 9;
            p_.polyline({{cx, cy}, {cx + 3, cy + 3}, {cx + 8.5f, cy - 3.5f}}, 1.4f, theme::green);
        }
        desc.draw(p_, x, r.y + 9 + 17 + 3);
        if (!owned) {
            const std::string label = can ? std::format("Buy · {} food", u.cost) : req;
            const Rect b{x, r.y + 9 + 17 + 3 + desc.height + 6, Context::buttonWidth(p_, label, Btn::Normal), 31};
            if (ui_.button(makeId("buy", int(u.id)), b, label, Btn::Normal, false, !can)) {
                if (!cmd::buyUpgrade(sim, u.id)) notice(std::format("Can't afford {} yet ({}).", u.name, req), StoryKind::Bad);
            }
        }
        p_.alpha = a0;
        f.done(t, h, 8);
    }
}

// ---- World ---------------------------------------------------------------------------------------------

void GameUi::tabWorld(Flow& f) {
    Sim& sim = *game_.sim();
    const World& w = *sim.world;
    const Weather& we = *sim.weather;
    h3(f, sim.biome->name);
    statGrid(f, {
        {"Seed", sim.seed},
        {"Climate", sim.biome->climate.snow ? "Cold winters" : "Mild winters"},
        {"Water table", std::format("{:.1f} cm deep", (w.waterTable - sim.physics->seasonalWT - w.surfBase) / 10)},
        {"Now", std::format("{} · {}°C", we.label(), int(js::round(we.temp)))},
        {"Coming", sim.colonyHas("weatherSense") ? std::string(weatherDef(we.next).label) : std::string("?")},
        {"Dry spell", std::format("{:.1f} days", we.droughtDays)},
        {"Cave-ins so far", std::to_string(sim.physics->collapses)},
    });
    bool events = cmd::randomEvents(sim);
    if (check(f, "events", events, "Random events (true RNG) are on")) cmd::setRandomEvents(sim, events);
    h4(f, "Views");
    {
        Renderer& r = game_.renderer();
        const std::vector<std::string> labels = {"Plan (P)", "Moisture (M)", "Trails (T)"};
        std::vector<float> widths;
        for (const auto& l : labels) widths.push_back(Context::buttonWidth(p_, l, Btn::Small));
        const float t = f.at(6);
        float h = 0;
        const auto rects = flowRow(f.x, t, f.w, widths, 24, &h);
        if (ui_.button(makeId("view-plan"), rects[0], labels[0], Btn::Small, r.view.show.plan)) planLocked = !r.view.show.plan;
        if (ui_.button(makeId("view-moist"), rects[1], labels[1], Btn::Small, r.view.show.moisture)) r.view.show.moisture = !r.view.show.moisture;
        if (ui_.button(makeId("view-pher"), rects[2], labels[2], Btn::Small, r.view.show.pher)) r.view.show.pher = !r.view.show.pher;
        f.done(t, h, 6);
    }
}

// ---- Game ----------------------------------------------------------------------------------------------

void GameUi::tabGame(Flow& f) {
    h3(f, "Game");
    {
        struct B { const char* id; const char* label; const char* icon; };
        static const B BTNS[] = {{"save", "Save now", "save"}, {"export", "Export save file", "export"}, {"import", "Import save file", "import"},
                                 {"menu", "New world / menu", "globe"}};
        std::vector<float> widths;
        for (const B& b : BTNS) widths.push_back(Context::buttonWidth(p_, b.label, Btn::Normal, b.icon));
        const float t = f.at(6);
        float h = 0;
        const auto rects = flowRow(f.x, t, f.w, widths, 31, &h);
        for (size_t k = 0; k < rects.size(); k++) {
            if (!ui_.button(makeId(BTNS[k].id), rects[k], BTNS[k].label, Btn::Normal, false, false, false, BTNS[k].icon)) continue;
            switch (k) {
                case 0: game_.saveNow(); break;
                case 1: game_.exportSave(); break;
                case 2: game_.importSave(); break;
                default: game_.showMenu(); break;
            }
        }
        f.done(t, h, 6);
    }
    muted(f, "The game autosaves every two minutes, when you minimize the window and when you close it.");
    Settings& s = game_.settings();
    if (check(f, "fps", s.showFps, "Show FPS")) s.save();
    if (check(f, "slow", s.slowOnEvents, "Slow down to 2× when something big happens")) s.save();
    h4(f, "Controls");
    {
        const TextStyle st{Face::Sans, 12, theme::ink};
        RichText rt;
        rt.layout(p_, st,
                  "<b>Pan</b> WASD / arrows / right-drag   <b>Zoom</b> wheel / + −<br>"
                  "<b>Pause</b> Space   <b>Speed</b> 1–6   <b>Hide HUD</b> H (great for recording)<br>"
                  "<b>Tools</b> I inspect · B dig tunnel · C chamber · X cancel plan<br>"
                  "<b>Views</b> P plan · M moisture · T trails · R roles   <b>Follow</b> V   <b>Director cam</b> O   "
                  "<b>Panel</b> Tab   <b>Fullscreen</b> F11   <b>Menu</b> Esc<br>"
                  "Click any notice with {icon:pin} to jump to where it happened. The <b>Story</b> tab keeps the full chronicle.",
                  f.w, 20.4f);
        const float t = f.at(0);
        rt.draw(p_, f.x, t);
        f.done(t, rt.height, 0);
    }
}

} // namespace ant::ui
