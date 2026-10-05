#pragma once
// Game: window, main loop (real-time ticking at 60 ticks/s x speed), camera input, the director
// camera and the frame. Milestone M4 = the full living simulation (colony, creatures, events,
// story markers); the UI panels, menu and saves join in M5.
#include <memory>
#include <optional>
#include <vector>

#include "app/CommandLine.h"
#include "app/Director.h"
#include "render/Renderer.h"
#include "sim/Sim.h"
#include "ui/Fonts.h"

namespace ant {

class Game {
public:
    explicit Game(const CommandLine& cl);
    ~Game();
    int run();    // interactive window
    int shot();   // --shot: one off-screen frame -> PNG

private:
    void newWorld();
    double focusX() const;
    FrameInputs inputs(double realTime, double realDt) const;
    void advance(double dt);            // run the sim for one frame's worth of ticks
    void drainOutbox();
    void handleEvent(sf::RenderWindow& window, const sf::Event& ev);
    void panKeys(double dt);
    void setSpeed(int s);
    void stopFollowing();
    void updateFollow();
    double nowMs() const;
    std::string title() const;

    CommandLine cl_;
    ui::Fonts fonts_;
    std::unique_ptr<Sim> sim_;
    Renderer renderer_;
    Director director_;
    std::optional<FollowRef> follow_;
    sf::Clock clock_;
    int speed_ = 1, lastSpeed_ = 1;
    double acc_ = 0;

    struct Drag { bool on = false, moved = false; double x = 0, y = 0, cx = 0, cy = 0; } drag_;
    bool focused_ = true;
};

} // namespace ant
