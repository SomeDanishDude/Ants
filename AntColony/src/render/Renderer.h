#pragma once
// Frame composition (port of render.js frame()). Pass structure:
//   1. scene RenderTexture: sky gradient, stars, sun/moon, clouds, parallax backdrop, pixel world
//      (terrain, flora, brood, ants, creatures), weather and effects
//      (the world image is lit by the lighting shader, render/Lighting + LightMap; G3-G4 hook in here)
//   2. the scene is drawn to the output target, then overlays (crown, creature tags), event
//      markers and the UI on top.
#include <array>
#include <functional>
#include <string>
#include <vector>

#include "render/AntSprites.h"
#include "render/Backdrop.h"
#include "render/Camera.h"
#include "render/Clouds.h"
#include "render/Effects.h"
#include "render/EntityDraw.h"
#include "render/IconAtlas.h"
#include "render/LightMap.h"
#include "render/Lighting.h"
#include "render/Markers.h"
#include "render/Overlays.h"
#include "render/Sky.h"
#include "render/WeatherFx.h"
#include "render/WorldView.h"

namespace ant {

class Sim;
namespace ui { class Fonts; }

// Time per stage of Renderer::frame (CPU side; attach to Renderer::profile in benchmarks).
struct RenderProfile {
    static constexpr int N = 12;
    std::array<double, N> ms{};
    int frames = 0;
    static const char* name(int k);
};

// What the renderer needs for one frame.
struct FrameInputs {
    const Sim* sim = nullptr;
    double realTime = 0;   // seconds since start (twinkle, crown bob)
    double realDt = 0;     // seconds since the previous frame
};

class Renderer {
public:
    Renderer();
    // New world: builds the seeded art (clouds, backdrop shapes, stars, sprites) and frames the camera.
    void attach(const Sim& sim, double focusX);
    void setFonts(const ui::Fonts* fonts) { fonts_ = fonts; }
    void resize(unsigned w, unsigned h);
    void frame(sf::RenderTarget& out, const FrameInputs& in);
    const IconAtlas& icons() const { return icons_; }

    Camera cam;
    WorldView view;
    Effects effects;
    Markers markers;
    RoleView roleView = RoleView::Pips;
    double uiScale = 1.0;                                       // M5: from the monitor DPI
    std::function<void(sf::RenderTarget&, const Camera&)> ui;   // M5: HUD, panel
    RenderProfile* profile = nullptr;                          // benchmarks only
    bool shaders = true;                                        // false: the CPU fallback (--no-shaders)

private:
    Sky sky_;
    Clouds clouds_;
    Backdrop backdrop_;
    WeatherFx weatherFx_;
    Overlays overlays_;
    IconAtlas icons_;
    AntSprites sprites_, raiderSprites_;
    const ui::Fonts* fonts_ = nullptr;
    sf::RenderTexture scene_;
    bool sceneOk_ = false;
    Lighting lighting_;
    LightMap lightMap_;
    bool lightingTried_ = false;
};

} // namespace ant
