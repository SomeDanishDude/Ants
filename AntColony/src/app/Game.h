#pragma once
// Game: window, main loop, camera input and the frame. Milestone M1 = world viewer (terrain, plants,
// sky, clouds, backdrop) with pan/zoom; the simulation, UI and saves join in later milestones.
#include <memory>
#include <vector>

#include "app/CommandLine.h"
#include "render/Clouds.h"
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
    FrameInputs inputs(double realTime) const;
    void handleEvent(sf::RenderWindow& window, const sf::Event& ev);
    void panKeys(double dt);

    CommandLine cl_;
    std::unique_ptr<Sim> sim_;
    Renderer renderer_;
    std::vector<CloudInstance> clouds_;   // M2: owned by Weather
    double cloud_ = 0.1;                  // M2: weather.cloud

    struct Drag { bool on = false, moved = false; double x = 0, y = 0, cx = 0, cy = 0; } drag_;
    bool focused_ = true;
};

} // namespace ant
