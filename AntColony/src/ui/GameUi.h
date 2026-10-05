#pragma once
// The game's screens (port of ui.js and the menu in main.js, without the god tools):
//   HUD: colony card, clock card (speed, Director, Roles), scout/director badges, roles legend,
//        notices, banner sign, toolbar + tool options, hover tooltip, inspector, FPS
//   side panel: Colony, Story, Manage, Upgrades, World, Game
//   menu: Continue, Play this world, Roll another, New world settings, Import
// Built immediately every frame from the game state (ui/Ui.h).
#include <array>
#include <deque>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "sim/Nest.h"
#include "sim/SimEvents.h"
#include "ui/Ui.h"

namespace ant {
class Game;
class Sim;
struct Ant;
struct Creature;
}

namespace ant::ui {

enum class Tool : uint8_t { Inspect, Plan, Chamber, Unplan };
enum class Tab : uint8_t { Colony, Story, Manage, Upgrades, World, Game };

class GameUi {
public:
    GameUi(Game& game, Context& ctx);

    // messages
    void notice(const std::string& text, StoryKind kind = StoryKind::Info, const ChronicleEntry* e = nullptr);
    void banner(const std::string& text, const std::string& sub, StoryKind kind = StoryKind::Info);
    void onSimEvent(const SimEvent& ev);    // story lines, weather, warnings, banners, notices
    void resetForWorld();                   // a new world started: season tracking, bars

    // controls (keyboard shortcuts call these too)
    void setTool(Tool t);
    void togglePanel(std::optional<Tab> tab = std::nullopt);
    void cycleRoles();
    void setHidden(bool h) { hidden = h; }
    bool planView() const;                  // the plan overlay is on (manage tools or locked by P)

    // per frame
    void frame(float dt);
    std::string describeCell(int x, int y, bool shortForm) const;   // hover tooltip text
    void setWorldHover(std::optional<std::array<double, 2>> world, float sx, float sy);   // mouse over the world (CSS px)

    Tool tool = Tool::Inspect;
    int brush = 3;
    ChamberType chamberType = ChamberType::Brood;
    int chamberSize = 1;
    bool hidden = false;
    bool planLocked = false;
    bool panelOpen = false;
    Tab tab = Tab::Colony;

private:
    struct Note { std::string text, icon; StoryKind kind = StoryKind::Info; std::optional<int> x, y; double born = 0; };
    struct BannerState { std::string text, sub; StoryKind kind = StoryKind::Info; double shown = -100; };
    // Vertical block flow with CSS margin collapsing (the panel's content).
    struct Flow {
        float x = 0, w = 0, y = 0, mb = 0;
        float at(float marginTop) const { return y + std::max(mb, marginTop); }
        void done(float top, float h, float marginBottom) { y = top + h; mb = marginBottom; }
    };

    // HUD
    void hud();
    void colonyCard();
    void clockCard();
    void badges();
    void legend();
    void notices();
    void bannerSign();
    void toolbar();
    void toolOptions();
    void inspector();
    void worldTooltip();
    void fpsLabel();
    // panel
    void panel();
    void tabColony(Flow& f);
    void tabStory(Flow& f, float viewTop, float viewBottom);
    void tabManage(Flow& f);
    void tabUpgrades(Flow& f);
    void tabWorld(Flow& f);
    void tabGame(Flow& f);
    void statGrid(Flow& f, const std::vector<std::pair<std::string, std::string>>& rows);
    void h3(Flow& f, const std::string& text);
    void h4(Flow& f, const std::string& text);
    void muted(Flow& f, const std::string& text);
    bool check(Flow& f, const char* id, bool& value, const std::string& label);
    void graph(const Rect& r);
    // menu
    void menu();

    std::string antText(const Ant& a, bool shortForm) const;
    std::string creatureText(const Creature& c, bool withState) const;
    void lookAt(int x, int y);

    Game& game_;
    Context& ui_;
    Painter& p_;
    std::deque<Note> notes_;
    BannerState banner_;
    int lastSeason_ = -1;
    std::string storyFilter_ = "all";
    double now_ = 0;
    float dt_ = 0;
    // world hover
    bool hoverWorld_ = false;
    double hwx_ = 0, hwy_ = 0;
    float hsx_ = 0, hsy_ = 0;
    // chronicle row layout cache (line counts per entry)
    std::vector<int> chronLines_;
    std::string chronKey_;
    // menu form
    struct MenuForm {
        bool open = false;
        std::string seed;
        int biome = 0, species = 0, start = 0, season = 0;
    } form_;
    // smoothed values
    float nestBar_ = -1;
    float scoutAlpha_ = 0, directorAlpha_ = 0;
};

} // namespace ant::ui
