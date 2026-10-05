#include "render/Renderer.h"

#include <algorithm>

#include "core/JsMath.h"
#include "gfx/ProcArt.h"
#include "sim/Colony.h"
#include "sim/Creatures.h"
#include "sim/Data.h"
#include "sim/Plants.h"
#include "sim/Sim.h"
#include "sim/Weather.h"
#include "sim/World.h"

namespace ant {

Renderer::Renderer() { icons_.build(); }

void Renderer::attach(const Sim& sim, double focusX) {
    const World& world = *sim.world;
    RenderArt art = makeRenderArt(sim.seed, world.W, world.surfBase, sim.biome->backdrop.style);
    clouds_.build(art.clouds);
    backdrop_.setShapes(std::move(art.backdrop));
    sky_.setStars(std::move(art.stars));
    sprites_ = buildAntSprites(*sim.species);
    raiderSprites_ = buildAntSprites(raiderSpecies(sim.seed, sim.speciesKey));
    weatherFx_.clear();
    effects.clear();
    markers.clear();
    cam.setWorld(world.W, world.H);
    cam.frameStart(focusX, world.surfBase);
}

void Renderer::resize(unsigned w, unsigned h) {
    if (w == 0 || h == 0) return;
    cam.setScreen(int(w), int(h));
    if (scene_.getSize() != sf::Vector2u(w, h)) sceneOk_ = scene_.resize({w, h});
}

void Renderer::frame(sf::RenderTarget& out, const FrameInputs& in) {
    if (!in.sim) return;
    const Sim& sim = *in.sim;
    if (!sceneOk_ || scene_.getSize() != out.getSize()) resize(out.getSize().x, out.getSize().y);
    if (!sceneOk_) return;
    const World& world = *sim.world;
    const Weather& weather = *sim.weather;
    cam.clamp();
    const double z = cam.zoom;
    const double hour = sim.time.hour();
    const double daylight = sim.time.daylight();
    const double cloud = weather.cloud;
    const SkyColors sky = skyAt(hour);
    const Rgb grey = shadeRgb({128, 138, 150}, 0.25 + 0.75 * daylight);
    const Rgb greyB = shadeRgb({166, 174, 184}, 0.25 + 0.75 * daylight);
    const Rgb skyTop = mixRgb(sky.top, grey, cloud * 0.75);
    const Rgb skyBot = mixRgb(sky.bot, greyB, cloud * 0.75);
    const double light = js::clamp(0.28 + 0.72 * daylight * (1 - cloud * 0.35), 0, 1);

    const double top = cam.top();
    auto sy = [&](double wy) { return (wy - top) * z; };
    const double horizon = sy(world.surfBase);

    sf::RenderTexture& t = scene_;
    t.setView(t.getDefaultView());
    sky_.drawGradient(t, float(sy(0)), float(std::max(sy(0) + 1, horizon)), skyTop, skyBot);
    if (horizon > 0) {
        sky_.drawStars(t, z, world.surfBase, sy(0), horizon, daylight, cloud, in.realTime);
        sky_.drawSunMoon(t, hour, horizon, z, cloud);
        clouds_.draw(t, cam, weather.clouds, cloud, daylight, horizon);
        const std::array<int, 3> bot = {js::toInt32(skyBot[0]), js::toInt32(skyBot[1]), js::toInt32(skyBot[2])};
        backdrop_.update(world, *sim.biome, sim.time.season(), bot, light);
        backdrop_.draw(t, cam, world.W);
    }

    // the pixel world
    view.begin(world, sim.plants->flora, cam, sim.time.tick);
    if (sim.colony) drawColony(view, *sim.colony, sprites_, roleView, z, view.lut());
    if (sim.creatures) drawCreatures(view, *sim.creatures, raiderSprites_, z, view.lut());
    view.end(world, daylight, cloud);
    view.draw(t, cam);
    weatherFx_.draw(t, cam, view, world, weather, in.realDt, light, effects);
    effects.draw(t, cam);
    t.display();

    sf::Sprite s(t.getTexture());
    out.draw(s);
    overlays_.draw(out, cam, view, sim.colony.get(), sim.creatures.get(), in.realTime, uiScale, fonts_);
    markers.draw(out, cam, icons_, fonts_, uiScale);
    if (ui) ui(out, cam);
}

} // namespace ant
