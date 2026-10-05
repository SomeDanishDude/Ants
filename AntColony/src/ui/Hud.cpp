// HUD: colony card, clock card, badges, roles legend, notices, banner sign, toolbar + tool
// options, hover tooltip, inspector and FPS (port of ui.js minus the god tools).
#include <algorithm>
#include <cmath>
#include <format>

#include "app/Game.h"
#include "core/JsMath.h"
#include "sim/Colony.h"
#include "sim/Commands.h"
#include "sim/Creatures.h"
#include "sim/Data.h"
#include "sim/Materials.h"
#include "sim/Nest.h"
#include "sim/Physics.h"
#include "sim/Sim.h"
#include "sim/Weather.h"
#include "sim/World.h"
#include "gfx/IconArt.h"
#include "ui/GameUi.h"

namespace ant::ui {

namespace {

const char* const SEASONS[] = {"Spring", "Summer", "Autumn", "Winter"};
constexpr double NOTE_FADE = 11, NOTE_GONE = 13;   // seconds (CSS: fade class at 11 s, 1.8 s transition, removed at 13 s)

std::string upper(std::string s) {
    for (auto& c : s) c = char(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

std::string fmt1(double v) { return std::format("{:.1f}", v); }

// CSS "ease" for the fades
float ease(float t) {
    t = std::clamp(t, 0.f, 1.f);
    // cubic-bezier(0.25, 0.1, 0.25, 1) approximated
    return t * t * (3 - 2 * t) * 0.85f + t * 0.15f;
}

const char* weatherIcon(const Weather& w) {
    if (w.precipSnow && w.rain > 0.02) return "snowcloud";
    switch (w.state) {
        case WeatherState::Clear: return "sun";
        case WeatherState::Partly: return "partly";
        case WeatherState::Overcast: return "cloud";
        case WeatherState::Drizzle: return "drizzle";
        case WeatherState::Rain: return "rain";
        case WeatherState::Storm: return "storm";
        case WeatherState::Deluge: return "wave";
        case WeatherState::Fog: return "fog";
        case WeatherState::Heat: return "fire";
        case WeatherState::Windy: return "wind";
        default: return "sun";
    }
}

sf::Color kindColor(StoryKind k) {
    return k == StoryKind::Good ? theme::noteGood : k == StoryKind::Bad ? theme::noteBad : theme::noteInfo;
}

void card(Painter& p, const Rect& r, float radius = 7) {
    p.shadow(r, radius, 3, 12, theme::rgba(0, 0, 0, 0.25f));
    p.box(r, radius, theme::card, theme::cardLine);
}

} // namespace

GameUi::GameUi(Game& game, Context& ctx) : game_(game), ui_(ctx), p_(ctx.p) {}

// ---- messages ------------------------------------------------------------------------------------

void GameUi::notice(const std::string& text, StoryKind kind, const ChronicleEntry* e) {
    Note n;
    n.text = text;
    n.kind = kind;
    n.born = now_;
    if (e) {
        n.icon = e->icon;
        n.x = e->x;
        n.y = e->y;
    }
    notes_.push_front(std::move(n));
    while (notes_.size() > 7) notes_.pop_back();
}

void GameUi::banner(const std::string& text, const std::string& sub, StoryKind kind) {
    banner_.text = text;
    banner_.sub = sub;
    banner_.kind = kind;
    banner_.shown = now_;
}

void GameUi::resetForWorld() {
    lastSeason_ = -1;
    nestBar_ = -1;
}

void GameUi::onSimEvent(const SimEvent& ev) {
    Sim* sim = game_.sim();
    if (!sim) return;
    switch (ev.kind) {
        case SimEvent::Kind::Story: {
            if (game_.demo()) return;
            const ChronicleEntry& e = ev.entry;
            notice(e.text, e.kind, &e);
            // big moments: slow the clock down so you don't miss them
            if (e.major && game_.settings().slowOnEvents && game_.speed() > 4) {
                game_.setSpeed(2);
                notice("{icon:stopwatch} Slowed to 2× for a big event (turn off in Panel → Game).", StoryKind::Info);
            }
            break;
        }
        case SimEvent::Kind::Banner: banner(ev.text, ev.b, ev.storyKind); break;
        case SimEvent::Kind::Notice: notice(ev.text, ev.storyKind); break;
        case SimEvent::Kind::StormWarning: {
            const bool snow = sim->weather->precipSnow;
            const bool deluge = ev.a == "deluge";
            banner(snow ? "A BLIZZARD IS COMING" : deluge ? "A DELUGE IS COMING" : "A STORM IS COMING",
                   deluge ? "Torrential rain is on its way. Tunnels may flood." : "Dark clouds are gathering on the horizon.", StoryKind::Warn);
            break;
        }
        case SimEvent::Kind::WeatherChanged:
            if (ev.a == "deluge" || ev.a == "storm") notice(sim->weather->label() + " has begun.", StoryKind::Bad);
            else if (ev.b == "storm" || ev.b == "deluge") notice("The storm is passing.", StoryKind::Info);
            break;
        default: break;
    }
}

// ---- controls ------------------------------------------------------------------------------------

void GameUi::setTool(Tool t) { tool = t; }

bool GameUi::planView() const { return tool == Tool::Plan || tool == Tool::Unplan || tool == Tool::Chamber || planLocked; }

void GameUi::togglePanel(std::optional<Tab> t) {
    if (t && !panelOpen) { tab = *t; panelOpen = true; }
    else if (t && *t != tab) tab = *t;
    else panelOpen = !panelOpen;
}

void GameUi::cycleRoles() {
    Renderer& r = game_.renderer();
    r.roleView = RoleView((int(r.roleView) + 1) % 3);
}

void GameUi::lookAt(int x, int y) { game_.lookAt(x, y); }

void GameUi::setWorldHover(std::optional<std::array<double, 2>> world, float sx, float sy) {
    hoverWorld_ = world.has_value();
    if (world) { hwx_ = (*world)[0]; hwy_ = (*world)[1]; }
    hsx_ = sx;
    hsy_ = sy;
}

// ---- frame ---------------------------------------------------------------------------------------

void GameUi::frame(float dt) {
    now_ = ui_.time();
    dt_ = dt;
    Sim* sim = game_.sim();
    if (sim && !game_.menuOpen() && !game_.demo()) {
        const int season = sim->time.season();
        if (lastSeason_ >= 0 && season != lastSeason_) banner(upper(SEASONS[season]) + " ARRIVES", "", StoryKind::Info);
        lastSeason_ = season;
    }
    // drop old notices
    while (!notes_.empty() && now_ - notes_.back().born > NOTE_GONE) notes_.pop_back();
    if (sim && !hidden) {
        ui_.layer(Layer::Hud);
        hud();
        if (panelOpen) panel();
    }
    bannerSign();
    if (sim && !hidden) worldTooltip();
    if (game_.menuOpen()) menu();
}

void GameUi::hud() {
    colonyCard();
    clockCard();
    badges();
    legend();
    notices();
    toolOptions();
    toolbar();
    inspector();
    fpsLabel();
}

// ---- colony card ---------------------------------------------------------------------------------

void GameUi::colonyCard() {
    Sim& sim = *game_.sim();
    const Colony* col = sim.colony.get();
    const Nest& nest = *sim.nest;
    int brood = 0;
    if (col) for (const auto& b : col->brood) if (b->alive) brood++;
    const int pop = col ? col->population() : 0;
    const int pct = int(js::round(nest.pct * 100));
    const std::string day = std::format("Day {} · {}{}", sim.dayNumber(), SEASONS[sim.time.season()], col && col->flightActive ? " · Flight" : "");
    const std::string line = std::format("{} ANTS · {} BROOD · {}% NEST", pop, brood, pct);
    std::string qs = "Queen {icon:queen}";
    if (!col || !col->queen) qs = "<bad>No queen</bad>";
    else if (col->queen->hp < col->queen->maxHp * 0.5) qs = "<bad>Queen hurt</bad>";
    const std::string starving = col && col->starving > 0.2 ? " · <bad>Starving!</bad>" : "";
    const std::string sub = std::format("{} · Food {}{} · {}", sim.species->name, col ? col->foodUnits : 0, starving, qs);

    const TextStyle topSt{Face::Serif, 12, theme::muted, 2.5f}, daySt{Face::Serif, 12, theme::muted, 0.5f};
    const TextStyle lineSt{Face::Serif, 21, theme::ink, 0.6f}, subSt{Face::Sans, 12, theme::muted};
    RichText subRt;
    subRt.layout(p_, subSt, sub, 0, 16);
    const float topW = p_.width(topSt, "COLONY") + p_.width(daySt, day);
    const float contentW = std::max({topW, p_.width(lineSt, line), subRt.width});
    const Rect r{14, 14, std::max(300.f, std::ceil(contentW) + 34), 94};
    ui_.region("colonyCard", r);
    card(p_, r);
    const float x = r.x + 17, w = r.w - 34;
    p_.text(topSt, x, 25, "COLONY", 14);
    p_.text(daySt, x + w - p_.width(daySt, day), 25, day, 14);
    p_.text(lineSt, x, 42, line, 24);
    // nest bar (width transitions over 0.5 s)
    const float target = float(std::clamp(nest.pct, 0.0, 1.0));
    nestBar_ = nestBar_ < 0 ? target : nestBar_ + (target - nestBar_) * std::min(1.f, dt_ * 6);
    p_.roundRect({x, 72, w, 3}, 2, theme::barBg);
    p_.pushClip({x, 72, w * nestBar_, 3});
    p_.roundRect({x, 72, w, 3}, 2, theme::accent);
    p_.popClip();
    subRt.draw(p_, x, 81);
    ui_.tooltip(makeId("colonyCard"), r, "Open the colony panel (Tab)");
    if (ui_.clicked(makeId("colonyCard"), r)) togglePanel(Tab::Colony);
}

// ---- clock card ------------------------------------------------------------------------------------

void GameUi::clockCard() {
    Sim& sim = *game_.sim();
    const Weather& w = *sim.weather;
    static const int SPEEDS[] = {0, 1, 2, 4, 8, 16, 32};
    const TextStyle timeSt{Face::Serif, 22, theme::ink}, seasonSt{Face::Serif, 12, theme::muted, 1}, weatherSt{Face::Sans, 13, theme::ink};
    const TextStyle spdSt{Face::Sans, 12, theme::ink};
    const std::string clock = sim.time.clock();
    const std::string season = std::format("{}, Year {}", SEASONS[sim.time.season()], sim.time.year() + 1);
    const std::string weather = std::format("{} · {}°C", w.label(), int(js::round(w.temp)));
    // speed buttons
    float spdW[7], rowW = 0;
    for (int k = 0; k < 7; k++) {
        spdW[k] = k == 0 ? 30.f : std::max(30.f, std::ceil(p_.width(spdSt, std::format("{}×", SPEEDS[k])) + 14));
        rowW += spdW[k] + (k ? 3 : 0);
    }
    static const char* ROLE_LABEL[] = {"pips", "colour", "off"};
    const std::string dirLabel = "Director", roleLabel = std::string("Roles: ") + ROLE_LABEL[int(game_.renderer().roleView)];
    const float iconW = p_.iconSize(16) + p_.width(spdSt, " ");
    const float dirW = std::ceil(p_.width(spdSt, dirLabel) + iconW + 18), roleW = std::ceil(p_.width(spdSt, roleLabel) + iconW + 18);
    const float toolsW = dirW + 3 + roleW;
    const float topW = p_.width(timeSt, clock) + 10 + p_.width(seasonSt, season);
    const float weatherW = p_.iconSize(16) + p_.width(weatherSt, " ") + p_.width(weatherSt, weather);
    const float inner = std::max({210.f - 26, rowW, toolsW, topW, weatherW});
    const Rect r{ui_.viewW - 14 - (inner + 26), 14, inner + 26, 116};
    ui_.region("clock", r);
    card(p_, r);
    const float x = r.x + 13, right = r.r() - 13;
    p_.text(timeSt, x, 23, clock, 25);
    p_.text(seasonSt, right - p_.width(seasonSt, season), 32, season, 14);
    {
        const float tw = p_.width(weatherSt, weather);
        p_.text(weatherSt, right - tw, 50, weather, 17);
        p_.icon(weatherIcon(w), right - tw - p_.width(weatherSt, " ") - p_.iconSize(16), 50 + (17 - p_.iconSize(16)) / 2, 16);
    }
    float bx = right - rowW;
    for (int k = 0; k < 7; k++) {
        const Rect b{bx, 73, spdW[k], 22};
        const bool on = SPEEDS[k] == game_.speed();
        const Id id = makeId("speed", k);
        const bool click = k == 0 ? ui_.speedButton(id, b, "", on, "pause") : ui_.speedButton(id, b, std::format("{}×", SPEEDS[k]), on);
        ui_.tooltip(id, b, k ? std::format("{}x speed ({})", SPEEDS[k], k) : std::string("Pause (Space)"));
        if (click) game_.setSpeed(SPEEDS[k]);
        bx += spdW[k] + 3;
    }
    const Rect dirR{right - toolsW, 99, dirW, 22}, roleR{right - roleW, 99, roleW, 22};
    if (ui_.speedButton(makeId("director"), dirR, dirLabel, game_.director().on, "camera")) game_.toggleDirector();
    ui_.tooltip(makeId("director"), dirR, "Director camera: automatically follows the most interesting thing happening (O)");
    if (ui_.speedButton(makeId("roles"), roleR, roleLabel, false, "tag")) cycleRoles();
    ui_.tooltip(makeId("roles"), roleR, "Ant roles: colored markers / full colour / off (R)");
}

// ---- scout / director badges -------------------------------------------------------------------------

void GameUi::badges() {
    Sim& sim = *game_.sim();
    bool scouts = false;
    if (sim.colony)
        for (const auto& a : sim.colony->ants)
            if (a->alive && a->task == Task::Scout && sim.world->bg[a->y * sim.world->W + a->x] == 0) { scouts = true; break; }
    scoutAlpha_ += ((scouts ? 1.f : 0.f) - scoutAlpha_) * std::min(1.f, dt_ / 0.6f * 2.5f);
    const Director& d = game_.director();
    const bool showDir = d.on && !d.reason.empty();
    directorAlpha_ += ((showDir ? 1.f : 0.f) - directorAlpha_) * std::min(1.f, dt_ / 0.5f * 2.5f);
    const float a0 = p_.alpha;
    if (scoutAlpha_ > 0.01f) {
        const TextStyle st{Face::Serif, 14, theme::muted, 1.5f};
        const std::string t = "SCOUT · OUT";
        const float w = std::ceil(p_.width(st, t)) + 30;
        const Rect r{ui_.viewW - 14 - w, 128, w, 30};
        p_.alpha = a0 * scoutAlpha_;
        p_.box(r, 7, theme::card, theme::cardLine);
        p_.text(st, r.x + 15, r.y + 7, t, 16);
    }
    if (directorAlpha_ > 0.01f && !d.reason.empty()) {
        const TextStyle st{Face::Sans, 12, theme::noteText};
        RichText rt;
        rt.layout(p_, st, "{icon:camera} " + d.reason, 276, 16);
        const Rect r{ui_.viewW - 14 - (rt.width + 24), 160, rt.width + 24, rt.height + 10};
        p_.alpha = a0 * directorAlpha_;
        p_.roundRect(r, 7, theme::rgba(22, 19, 15, 0.78f));
        rt.draw(p_, r.x + 12, r.y + 5);
    }
    p_.alpha = a0;
}

// ---- roles legend ------------------------------------------------------------------------------------

void GameUi::legend() {
    Sim& sim = *game_.sim();
    const RoleView mode = game_.renderer().roleView;
    if (mode == RoleView::Off || !sim.colony) return;
    int counts[size_t(Role::Count)] = {};
    for (const auto& a : sim.colony->ants) if (a->alive) counts[size_t(roleOf(*a))]++;
    static const Role ORDER[] = {Role::Queen, Role::Nurse, Role::Dig, Role::Forage, Role::Scout, Role::Trash, Role::Defend, Role::Soldier, Role::Alate, Role::Rest};
    std::vector<Role> rows;
    for (Role k : ORDER) if (counts[size_t(k)] || k == Role::Queen) rows.push_back(k);
    const TextStyle titleSt{Face::Serif, 10, theme::muted, 2}, rowSt{Face::Sans, 12, theme::ink}, numSt{Face::Sans, 12, theme::muted};
    const std::string title = mode == RoleView::Tint ? "ROLES · colour view" : "ROLES";
    float cw = p_.width(titleSt, title);
    for (Role k : rows) cw = std::max(cw, 10 + 6 + p_.width(rowSt, roleInfo(k).name) + 6 + p_.width(numSt, std::to_string(counts[size_t(k)])));
    const float h = 1 + 6 + 11 + 3 + 18.6f * float(rows.size()) + 7 + 1;
    const Rect r{14, ui_.viewH - 14 - h, std::max(150.f, std::ceil(cw) + 22), h};
    ui_.region("legend", r);
    card(p_, r);
    const float x = r.x + 11;
    p_.text(titleSt, x, r.y + 7, title, 11);
    float y = r.y + 21;
    for (Role k : rows) {
        const RoleInfo& ri = roleInfo(k);
        const Rect sw{x, y + (18.6f - 10) / 2, 10, 10};
        p_.box(sw, 2, draw::hex(ri.color), theme::rgba(0, 0, 0, 0.25f));
        p_.text(rowSt, x + 16, y, ri.name, 18.6f);
        const std::string n = std::to_string(counts[size_t(k)]);
        p_.text(numSt, r.r() - 11 - p_.width(numSt, n), y, n, 18.6f);
        y += 18.6f;
    }
    ui_.tooltip(makeId("legend"), r, "Click to change how roles are shown (R)");
    if (ui_.clicked(makeId("legend"), r)) cycleRoles();
}

// ---- notices -----------------------------------------------------------------------------------------

void GameUi::notices() {
    const TextStyle st{Face::Sans, 12.5f, theme::noteText};
    float y = 130;
    int k = 0;
    for (const Note& n : notes_) {
        const bool loc = n.x.has_value();
        const float iconW = n.icon.empty() ? 0.f : 16.f + 6;
        const float pinW = loc ? 6.f + 16 : 0.f;
        RichText rt;
        rt.layout(p_, st, n.text, 330 - 3 - 20 - iconW - pinW, 16);
        const float h = std::max(16.f, rt.height) + 12;
        const Rect r{14, y, 330, h};
        const double age = now_ - n.born;
        const float alpha = age < NOTE_FADE ? 1.f : 1.f - ease(float((age - NOTE_FADE) / 1.8));
        const float a0 = p_.alpha;
        p_.alpha = a0 * alpha;
        const Id id = makeId("note", int64_t(n.born * 1000) ^ (int64_t(k) << 40));
        if (loc) ui_.region(std::format("note{}", k), r);
        const bool hot = loc && ui_.hovered(r);
        // left border strip and background, clipped apart so the translucent colours don't overlap
        p_.pushClip({r.x, r.y, 3, r.h});
        p_.roundRect(r, 5, kindColor(n.kind));
        p_.popClip();
        p_.pushClip({r.x + 3, r.y, r.w - 3, r.h});
        p_.roundRect(r, 5, hot ? theme::noteHover : theme::noteBg);
        p_.popClip();
        float x = r.x + 13;
        if (!n.icon.empty()) { p_.icon(n.icon, x, r.y + 6, 16); x += iconW; }
        rt.draw(p_, x, r.y + 6);
        if (loc) {
            const float a1 = p_.alpha;
            p_.alpha = a1 * 0.75f;
            p_.icon("pin", r.r() - 10 - 16, r.y + 6, 16);
            p_.alpha = a1;
            ui_.tooltip(id, r, "Click to look");
            if (ui_.clicked(id, r)) lookAt(*n.x, *n.y);
        }
        p_.alpha = a0;
        y += h + 5;
        k++;
    }
}

// ---- banner sign -------------------------------------------------------------------------------------

void GameUi::bannerSign() {
    if (banner_.text.empty()) return;
    const double t = now_ - banner_.shown;
    if (t > 4.2 + 0.6 || t < 0) return;
    const float k = t < 4.2 ? ease(float(t / 0.6)) : 1.f - ease(float((t - 4.2) / 0.6));
    if (k <= 0.001f) return;
    ui_.layer(Layer::Banner);
    const TextStyle titleSt{Face::Serif, 40, theme::cream, 4}, subSt{Face::Serif, 15, theme::hex(0xe6dcc6)};
    const float tw = p_.width(titleSt, banner_.text);
    const float sw = banner_.sub.empty() ? 0 : p_.width(subSt, banner_.sub);
    const float w = std::ceil(std::max(tw, sw)) + 72 + 6;
    const float h = 3 + 16 + 46 + 8 + 3 + (banner_.sub.empty() ? 0.f : 6.f + 17) + 14 + 3;
    const float x = std::round(ui_.viewW / 2 - w / 2), y = std::round(ui_.viewH * 0.22f - 10 * (1 - k));
    sf::Color fill = theme::green, border = theme::greenDark, inset = theme::hex(0x3f7f4f);
    if (banner_.kind == StoryKind::Bad) { fill = theme::hex(0x6b2f26); border = theme::hex(0x4a1f19); inset = theme::hex(0x8a4034); }
    if (banner_.kind == StoryKind::Warn) { fill = theme::hex(0x3c4a5c); border = theme::hex(0x263140); inset = theme::hex(0x56677d); }
    const float a0 = p_.alpha;
    p_.alpha = a0 * k;
    // clip-path: the top corners are cut off at 45 degrees (14 px); each layer is that octagon inset
    auto shape = [&](float d) {
        const float c = 14 - d;
        return std::vector<sf::Vector2f>{{x + d + std::max(0.f, c), y + d}, {x + w - d - std::max(0.f, c), y + d}, {x + w - d, y + d + std::max(0.f, c)},
                                         {x + w - d, y + h - d}, {x + d, y + h - d}, {x + d, y + d + std::max(0.f, c)}};
    };
    p_.polygon(shape(0), border);
    p_.polygon(shape(3), inset);
    p_.polygon(shape(5), fill);
    p_.text(titleSt, std::round(x + (w - tw) / 2), y + 19, banner_.text, 46);
    const float lw = std::round((w - 6) * 0.46f);
    p_.rect({std::round(x + (w - lw) / 2), y + 19 + 46 + 8, lw, 3}, theme::hex(0xd8c24a));
    if (!banner_.sub.empty()) p_.text(subSt, std::round(x + (w - sw) / 2), y + 19 + 46 + 8 + 3 + 6, banner_.sub, 17);
    p_.alpha = a0;
    ui_.layer(Layer::Hud);
}

// ---- toolbar -----------------------------------------------------------------------------------------

namespace {
struct ToolDef { Tool id; const char* key; const char* icon; const char* name; const char* tip; };
const ToolDef TOOLS[] = {
    {Tool::Inspect, "I", "inspect", "Inspect", "Click an ant, creature or soil to inspect it. Drag to pan."},
    {Tool::Plan, "B", "pickaxe", "Dig tunnel", "Paint tunnels for the workers to dig."},
    {Tool::Chamber, "C", "chamber", "Chamber", "Place a chamber for the workers to dig. Connect it with a tunnel."},
    {Tool::Unplan, "X", "cancel", "Cancel plan", "Remove planned tunnels / your chambers."},
};
} // namespace

void GameUi::toolbar() {
    const TextStyle nameSt{Face::Sans, 10.5f, theme::darkText}, keySt{Face::Sans, 9, theme::darkKey}, groupSt{Face::Sans, 9, theme::darkLabel, 2};
    // items: group label, tools, separators, panel button
    struct Item { int kind; int tool; std::string label; float w; };   // kind 0 group, 1 tool, 2 sep, 3 panel
    std::vector<Item> items;
    auto toolW = [&](const char* name) { return std::max(54.f, std::ceil(p_.width(nameSt, name)) + 14); };
    items.push_back({0, 0, "LOOK", 12 + 4});
    items.push_back({1, 0, "", toolW(TOOLS[0].name)});
    items.push_back({2, 0, "", 1 + 8});
    items.push_back({0, 0, "MANAGE", 12 + 4});
    for (int k = 1; k < 4; k++) items.push_back({1, k, "", toolW(TOOLS[k].name)});
    items.push_back({2, 0, "", 1 + 8});
    items.push_back({3, 0, "", toolW("Panel")});
    float w = 16;
    for (size_t k = 0; k < items.size(); k++) w += items[k].w + (k ? 3 : 0);
    const float groupMax = p_.width(groupSt, "MANAGE");
    const float h = std::max(44.f, std::ceil(groupMax)) + 10;
    const Rect r{std::round(ui_.viewW / 2 - w / 2), ui_.viewH - 12 - h, w, h};
    ui_.region("toolbar", r);
    p_.shadow(r, 10, 4, 16, theme::rgba(0, 0, 0, 0.35f));
    p_.roundRect(r, 10, theme::dark);
    float x = r.x + 8;
    const float ty = r.y + (h - 44) / 2;
    for (const Item& it : items) {
        if (it.kind == 0) {
            const float gw = p_.width(groupSt, it.label);
            p_.textVertical(groupSt, x + 2, std::round(r.y + (h - gw) / 2), it.label);
        } else if (it.kind == 2) {
            p_.rect({x + 4, r.y + (h - 38) / 2, 1, 38}, theme::darkSep);
        } else {
            const bool panelBtn = it.kind == 3;
            const ToolDef* td = panelBtn ? nullptr : &TOOLS[it.tool];
            const Rect b{x, ty, it.w, 44};
            const Id id = makeId("tool", panelBtn ? 99 : it.tool);
            const bool on = !panelBtn && tool == td->id;
            const bool hot = ui_.hovered(b);
            if (on) p_.box(b, 7, theme::rgba(227, 194, 107, 0.2f), theme::gold);
            else if (hot) p_.roundRect(b, 7, theme::rgba(255, 255, 255, 0.07f));
            const char* icon = panelBtn ? "panel" : td->icon;
            p_.icon(icon, b.x + (b.w - 16) / 2, b.y + 5 + 2, 16, iconIsGlyph(icon) ? theme::darkText : sf::Color::White);
            const char* name = panelBtn ? "Panel" : td->name;
            p_.text(nameSt, std::round(b.x + (b.w - p_.width(nameSt, name)) / 2), b.y + 26, name, 14);
            const char* key = panelBtn ? "Tab" : td->key;
            p_.text(keySt, b.r() - 5 - p_.width(keySt, key), b.y + 2, key, 12);
            ui_.tooltip(id, b, panelBtn ? std::string("Colony & world panel (Tab)") : std::format("{} ({}) — {}", td->name, td->key, td->tip));
            if (ui_.clicked(id, b)) {
                if (panelBtn) togglePanel();
                else setTool(td->id);
            }
        }
        x += it.w + 3;
    }
}

void GameUi::toolOptions() {
    if (tool == Tool::Inspect) return;
    const TextStyle lblSt{Face::Sans, 11, theme::darkLabel, 1}, valSt{Face::Sans, 12, theme::darkText}, hintSt{Face::SansItalic, 12, theme::darkLabel};
    const TextStyle chipSt{Face::Sans, 12, theme::darkText};
    const std::string hint = "Workers dig planned cells that touch existing tunnels.";
    struct ChipDef { std::string label; int value; };
    static const std::vector<std::pair<ChamberType, const char*>> TYPES = {
        {ChamberType::Brood, "Nursery"}, {ChamberType::Food, "Granary"}, {ChamberType::Rest, "Gallery"}, {ChamberType::Midden, "Midden"}, {ChamberType::Queen, "Royal"}};
    static const char* SIZES[] = {"S", "M", "L"};
    auto chipW = [&](const std::string& s) { return std::ceil(p_.width(chipSt, s)) + 20; };
    // measure the row
    float w = 20;
    const bool brushTool = tool == Tool::Plan || tool == Tool::Unplan;
    const float brushW = 6 + p_.width(lblSt, "BRUSH") + 5 + 133 + 5 + 18;
    if (brushTool) w += brushW;
    float typeW = 0, sizeW = 0;
    if (tool == Tool::Chamber) {
        typeW = 6 + p_.width(lblSt, "TYPE");
        for (const auto& t : TYPES) typeW += 5 + chipW(t.second);
        sizeW = 5 + 6 + p_.width(lblSt, "SIZE");
        for (const char* s : SIZES) sizeW += 5 + chipW(s);
        w += typeW + sizeW;
    }
    w += 5 + 8 + p_.width(hintSt, hint);
    w = std::ceil(w);
    const Rect r{std::round(ui_.viewW / 2 - w / 2), ui_.viewH - 78 - 32, w, 32};
    ui_.region("toolOpts", r);
    p_.roundRect(r, 8, theme::dark);
    float x = r.x + 10;
    const float cy = r.y + 16;
    if (brushTool) {
        x += 6;
        x += p_.text(lblSt, x, cy - 7.5f, "BRUSH", 15) + 5;
        double v = brush;
        if (ui_.slider(makeId("brush"), {x, cy - 10, 133, 20}, v, cmd::BRUSH_MIN, cmd::BRUSH_MAX, 1)) brush = int(v);
        x += 133 + 5;
        p_.text(valSt, x, cy - 8, std::to_string(brush), 16);
        x += 18;
    }
    if (tool == Tool::Chamber) {
        x += 6;
        x += p_.text(lblSt, x, cy - 7.5f, "TYPE", 15);
        for (size_t k = 0; k < TYPES.size(); k++) {
            x += 5;
            const float cw = chipW(TYPES[k].second);
            if (ui_.chip(makeId("ctype", int64_t(k)), {x, cy - 11, cw, 22}, TYPES[k].second, chamberType == TYPES[k].first)) chamberType = TYPES[k].first;
            x += cw;
        }
        x += 5 + 6;
        x += p_.text(lblSt, x, cy - 7.5f, "SIZE", 15);
        for (int k = 0; k < 3; k++) {
            x += 5;
            const float cw = chipW(SIZES[k]);
            if (ui_.chip(makeId("csize", k), {x, cy - 11, cw, 22}, SIZES[k], chamberSize == k)) chamberSize = k;
            x += cw;
        }
    }
    x += 5 + 8;
    p_.text(hintSt, x, cy - 8, hint, 16);
}

// ---- inspector ---------------------------------------------------------------------------------------

std::string GameUi::antText(const Ant& a, bool shortForm) const {
    static const char* TASK[] = {"Resting", "Digger", "Forager", "Scout", "Nurse", "Cleaner", "Defender", "Laying eggs", "Nuptial flight"};
    std::string s = std::format("<b>{}</b> · {}<br>{} days old{}", casteLabel(a.caste), TASK[size_t(a.task)], fmt1(a.age), a.callow > 0 ? " (callow)" : "");
    static const char* CARRY[] = {"", "soil", "food", "brood", "trash"};
    if (a.carry > 0 && a.carry < 5) {
        std::string what = CARRY[a.carry];
        if (a.carry == Carry::FOOD) {
            what = a.carrySub < FOOD_NAMES.size() ? std::string(FOOD_NAMES[a.carrySub]) : "food";
            for (auto& c : what) c = char(std::tolower(static_cast<unsigned char>(c)));
        }
        s += "<br>Carrying " + what;
    }
    if (!shortForm) s += std::format("<br>Health {}%{}", int(js::round(a.hp / a.maxHp * 100)), a.drown > 0 ? " · <bad>drowning</bad>" : "");
    return s;
}

std::string GameUi::creatureText(const Creature& c, bool withState) const {
    std::string s = std::format("<b>{}</b><br>Health {}%", creatureDef(c.type).name, std::max(0, int(js::round(c.hp / c.maxHp * 100))));
    if (withState) s += std::string("<br>") + cstateKey(c.state);
    return s;
}

void GameUi::inspector() {
    const Ant* a = game_.selectedAnt();
    const Creature* c = a ? nullptr : game_.selectedCreature();
    if (!a && !c) { game_.clearSelection(); return; }
    const TextStyle headSt{Face::Serif, 11, theme::muted, 2.5f}, bodySt{Face::Sans, 13, theme::ink};
    RichText rt;
    rt.layout(p_, bodySt, a ? antText(*a, false) : creatureText(*c, true), 204, 19.5f);
    const float h = 1 + 8 + 16.5f + 4 + rt.height + 6 + 24 + 10 + 1;
    const Rect r{180, ui_.viewH - 14 - h, 230, h};
    ui_.region("inspect", r);
    card(p_, r);
    const float x = r.x + 13;
    p_.text(headSt, x, r.y + 9, a ? "ANT" : "CREATURE", 16.5f);
    // close (x)
    const TextStyle xSt{Face::Serif, 16, theme::muted};
    const float xw = p_.width(xSt, "×");
    const Rect xr{r.r() - 13 - xw, r.y + 9, xw, 16.5f};
    p_.text(xSt, xr.x, xr.y + (16.5f - 12) / 2 - 2, "×", 16);
    if (ui_.clicked(makeId("inspectClose"), xr)) { game_.clearSelection(); return; }
    rt.draw(p_, x, r.y + 9 + 16.5f + 4);
    const std::string label = game_.followingSelection() ? "Stop following" : "Follow (V)";
    const Rect fb{x, r.y + 9 + 16.5f + 4 + rt.height + 6, Context::buttonWidth(p_, label, Btn::Small), 24};
    if (ui_.button(makeId("follow"), fb, label, Btn::Small)) game_.toggleFollowSelection();
}

// ---- hover tooltip over the world ----------------------------------------------------------------------

std::string GameUi::describeCell(int x, int y, bool shortForm) const {
    Sim& sim = *game_.sim();
    const World& w = *sim.world;
    if (!w.inb(x, y)) return {};
    if (sim.colony)
        if (const Ant* a = sim.colony->antAt(x, y, 2.5)) return antText(*a, shortForm);
    if (sim.creatures)
        if (const Creature* c = sim.creatures->at(x, y, 5)) return creatureText(*c, false);
    if (sim.colony)
        if (const Brood* b = sim.colony->broodNear(x, y, 1.5))
            return std::format("<b>{}</b> ({})<br>{}", stageName(b->stage), casteKey(b->caste),
                               b->stage == Stage::LARVA ? std::format("Meals {}{}", b->meals, b->hungry ? " · hungry" : "")
                                                        : std::format("{} days in stage", js::round(b->age * 10) / 10));
    const int i = y * w.W + x;
    const uint8_t m = w.mat[i];
    const int depth = y - w.surf[size_t(x)];
    std::string name(MAT_NAMES[m]);
    if (m == M::AIR) name = w.bg[i] ? "Tunnel" : "Air";
    if (m == M::FOOD) name = w.sub[i] < FOOD_NAMES.size() ? std::string(FOOD_NAMES[w.sub[i]]) : "Food";
    if (m == M::LOOSE) {
        std::string sub(w.sub[i] < MAT_NAMES.size() ? MAT_NAMES[w.sub[i]] : "soil");
        for (auto& c : sub) c = char(std::tolower(static_cast<unsigned char>(c)));
        name = "Loose " + sub;
    }
    std::string s = "<b>" + name + "</b>";
    if (const Chamber* ch = sim.nest->chamberAt(x, y)) s += std::string(" · ") + chamberInfo(ch->type).name;
    if (MP.moistHold[m]) s += std::format("<br>Moisture {}%", int(js::round(w.moist[i] / 2.55)));
    if (depth > 0) s += std::format("<br>Depth {} cm · {}°C", fmt1(depth / 10.0), int(js::round(sim.weather->tempAt(depth))));
    if ((w.flags[i] & Flag::PLAN) && MP.solid[m]) s += "<br><i>Planned for digging</i>";
    if (!shortForm && depth > 0 && y > w.waterTable - sim.physics->seasonalWT) s += "<br><i>Below the water table</i>";
    return s;
}

void GameUi::worldTooltip() {
    if (!hoverWorld_) return;
    const std::string txt = describeCell(int(std::floor(hwx_)), int(std::floor(hwy_)), true);
    if (txt.empty()) return;
    ui_.layer(Layer::Tooltip);
    const TextStyle st{Face::Sans, 12, theme::noteText};
    RichText rt;
    rt.layout(p_, st, txt, 242, 17.4f);
    const float w = std::ceil(rt.width) + 18, h = rt.height + 12;
    const float x = std::min(ui_.viewW - w - 8, hsx_ + 16), y = std::min(ui_.viewH - h - 8, hsy_ + 14);
    const Rect r{std::round(x), std::round(y), w, h};
    p_.roundRect(r, 5, theme::tipBg);
    rt.draw(p_, r.x + 9, r.y + 6);
    ui_.layer(Layer::Hud);
}

void GameUi::fpsLabel() {
    if (!game_.settings().showFps) return;
    const TextStyle st{Face::Sans, 11, theme::hex(0xe9e0cf)};
    const std::string t = std::format("{} fps · {} tps", game_.fps(), game_.tps());
    const float w = p_.width(st, t);
    const float x = ui_.viewW - 8 - w, y = ui_.viewH - 4 - 15;
    TextStyle sh = st;
    sh.color = theme::rgba(0, 0, 0, 0.7f);
    p_.text(sh, x, y + 1, t, 15);
    p_.text(st, x, y, t, 15);
}

} // namespace ant::ui
