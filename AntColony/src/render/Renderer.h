#pragma once
// Frame composition (port of render.js frame()). Pass structure:
//   1. scene RenderTexture: sky gradient, stars, sun/moon, clouds, parallax backdrop, pixel world,
//      weather and effects        <- the G1-G4 lighting/bloom shaders hook in here
//   2. the scene is drawn to the output target, then overlays / markers / UI on top.
#include <functional>
#include <string>
#include <vector>

#include "render/Backdrop.h"
#include "render/Camera.h"
#include "render/Clouds.h"
#include "render/Effects.h"
#include "render/Sky.h"
#include "render/WeatherFx.h"
#include "render/WorldView.h"
#include "sim/Time.h"

namespace ant {

class World;
class Weather;
struct Biome;

// What the renderer needs from the simulation for one frame.
struct FrameInputs {
    const World* world = nullptr;
    const std::vector<uint32_t>* flora = nullptr;
    const Biome* biome = nullptr;
    const Weather* weather = nullptr;
    Time time;
    double realTime = 0;                             // seconds since start (star twinkle)
    double realDt = 0;                               // seconds since the previous frame
};

class Renderer {
public:
    // New world: builds the seeded art (clouds, backdrop shapes, stars) and frames the camera.
    void attach(const std::string& seed, const World& world, const Biome& biome, double focusX);
    void resize(unsigned w, unsigned h);
    void frame(sf::RenderTarget& out, const FrameInputs& in);

    Camera cam;
    WorldView view;
    Effects effects;
    std::function<void(WorldView&)> plotEntities;              // M3: ants, brood, creatures
    std::function<void(sf::RenderTarget&, const Camera&)> overlays;   // crown, tags, markers, UI

private:
    Sky sky_;
    Clouds clouds_;
    Backdrop backdrop_;
    WeatherFx weatherFx_;
    sf::RenderTexture scene_;
    bool sceneOk_ = false;
};

} // namespace ant
