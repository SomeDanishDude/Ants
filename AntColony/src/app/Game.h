#pragma once
// Game: window, main loop (real-time ticking at 60 ticks/s x speed), the menu with a live demo world
// behind it, input routing between the UI and the world, the manager tools, the director camera,
// saving (autosave every two minutes, when minimized and on close) and the window's remembered
// placement. Port of main.js + input.js (without the god tools).
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "app/CommandLine.h"
#include "app/Director.h"
#include "app/SaveWorker.h"
#include "app/Settings.h"
#include "io/Save.h"
#include "render/Renderer.h"
#include "sim/Sim.h"
#include "ui/Fonts.h"
#include "ui/GameUi.h"
#include "ui/Paint.h"
#include "ui/Ui.h"

namespace ant {

struct Ant;
struct Creature;

class Game {
public:
    explicit Game(const CommandLine& cl);
    ~Game();
    int run();    // interactive window
    int shot();   // --shot: one off-screen frame -> PNG

    // ---- what the screens read and do ----
    Sim* sim() { return sim_.get(); }
    bool demo() const { return demo_; }
    Renderer& renderer() { return renderer_; }
    Director& director() { return director_; }
    Settings& settings() { return settings_; }
    ui::GameUi& screens() { return *screens_; }
    int speed() const { return speed_; }
    void setSpeed(int s);
    int fps() const { return fps_; }
    int tps() const { return tps_; }
    bool menuOpen() const { return menuOpen_; }
    bool busy() const { return bool(pending_); }
    const std::optional<io::SaveInfo>& continueInfo() const { return continueInfo_; }

    void lookAt(double x, double y);
    void toggleDirector();
    const Ant* selectedAnt() const;
    const Creature* selectedCreature() const;
    void clearSelection();
    bool followingSelection() const;
    void toggleFollowSelection();

    void showMenu();
    void hideMenu();
    void playThisWorld();
    void rollAnother();
    void generateWorld(const SimOptions& o);
    void continueSave();
    void saveNow();
    void exportSave();
    void importSave();
    void toggleFullscreen();

private:
    void start(std::unique_ptr<Sim> sim, bool demo);
    void newDemoWorld();
    double focusX() const;
    FrameInputs inputs(double realTime, double realDt) const;
    void advance(double dt);
    void drainOutbox();
    void handleEvent(const sf::Event& ev);
    void worldKey(char32_t c);
    void worldKeyCode(const sf::Event::KeyPressed& k);
    void panKeys(double dt);
    void stopFollowing();
    void updateFollow();
    void select(int x, int y);
    void applyTool(double wx, double wy, bool first);
    void drawCursor();
    void autosave(bool sync = false);
    void pollSaves();
    void loadBytes(const std::vector<uint8_t>& bytes, const std::string& what);
    double nowMs() const;
    void later(std::function<void()> f) { pending_ = std::move(f); }
    void buildUi(float dt, double time);
    float uiScale() const { return renderer_.uiScale <= 0 ? 1.f : float(renderer_.uiScale); }

    CommandLine cl_;
    Settings settings_;
    ui::Fonts fonts_;
    std::unique_ptr<Sim> sim_;
    Renderer renderer_;
    Director director_;
    std::unique_ptr<ui::Painter> painter_;
    std::unique_ptr<ui::Context> ctx_;
    std::unique_ptr<ui::GameUi> screens_;
    SaveWorker saver_;
    std::optional<io::SaveInfo> continueInfo_;
    std::optional<FollowRef> follow_;
    struct Selection { enum class Kind { None, Ant, Creature } kind = Kind::None; int id = 0; } selection_;
    sf::RenderWindow* window_ = nullptr;
    sf::Clock clock_;
    int speed_ = 1, lastSpeed_ = 1;
    double acc_ = 0;
    bool demo_ = true, menuOpen_ = false, fullscreen_ = false;
    int fps_ = 0, tps_ = 0, frames_ = 0, ticks_ = 0;
    double fpsT_ = 0, autosaveT_ = 0;
    std::function<void()> pending_;

    struct Drag { bool on = false, moved = false; int button = 0; double x = 0, y = 0, cx = 0, cy = 0; } drag_;
    bool painting_ = false;
    double mouseX_ = -1, mouseY_ = -1;   // device px
    bool mouseInside_ = false;
    bool focused_ = true, minimized_ = false;
};

} // namespace ant
