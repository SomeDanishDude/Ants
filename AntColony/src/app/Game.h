#pragma once
// Game: window, main loop (real-time ticking at 60 ticks/s x speed), camera input and the frame.
// Milestone M2 = a living world without ants: weather, rain/snow/floods, lightning, seasons.
// Colony, UI and saves join in later milestones.
#include <memory>
#include <vector>

#include "app/CommandLine.h"
#include "render/Renderer.h"
#include "sim/Sim.h"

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
    std::string title() const;

    CommandLine cl_;
    std::unique_ptr<Sim> sim_;
    Renderer renderer_;
    int speed_ = 1, lastSpeed_ = 1;
    double acc_ = 0;

    struct Drag { bool on = false, moved = false; double x = 0, y = 0, cx = 0, cy = 0; } drag_;
    bool focused_ = true;
};

} // namespace ant
