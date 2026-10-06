#include "render/Renderer.h"

#include <algorithm>
#include <chrono>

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

namespace {
constexpr double BLOOM = 0.9;   // G3: strength of the glow added onto the scene
} // namespace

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
    lightMap_.reset();
    particles_.clear();
    boltSeen_ = false;
    cam.frameStart(focusX, world.surfBase);
}

void Renderer::resize(unsigned w, unsigned h) {
    if (w == 0 || h == 0) return;
    cam.setScreen(int(w), int(h));
    if (scene_.getSize() != sf::Vector2u(w, h)) sceneOk_ = scene_.resize({w, h});
}

// G4: where particles come from this frame (besides the rain, which WeatherFx hands over). Runs
// before the world image is rebuilt, so view.buf still shows the last frame: dust takes the colour
// the soil had there.
void Renderer::particleSources(const Sim& sim, double dt) {
    const World& world = *sim.world;
    const Weather& weather = *sim.weather;
    // dust where soil opened up (digging, erosion) or fell into the dug space (cave-ins)
    const LightField& field = lightMap_.field();
    int budget = 120;   // particles per frame (at high speed many cells change at once)
    for (const LightField::Change& c : field.changes()) {
        const uint8_t now = field.classAt(c.i);
        const bool opened = c.was == 0 && now != 0, filled = c.was != 0 && now == 0;
        if (!opened && !filled) continue;
        const int x = c.i % world.W, y = c.i / world.W;
        // the soil's colour in the last frame: the cell itself when it was dug, the ground below it when it filled
        const int vx = x - view.x0, vy = y - view.y0 + (filled ? 1 : 0);
        if (vx < 0 || vy < 0 || vx >= view.vw || vy >= view.vh) continue;
        const uint32_t col = view.buf[size_t(vy) * size_t(view.vw) + size_t(vx)];
        if (!(col >> 24)) continue;
        particles_.dust(x, y, col | 0xff000000u, opened ? 4 : 2);
        if ((budget -= 4) <= 0) break;
    }
    // sparks where lightning strikes (once per bolt)
    if (weather.lightning) {
        if (!boltSeen_) particles_.sparks(weather.lightning->x, weather.lightning->y, 36);
        boltSeen_ = true;
    } else {
        boltSeen_ = false;
    }
    const double wind = weather.wind * weather.windDir;
    particles_.ambientLeaves(cam, world, sim.time.season(), wind, dt);
    particles_.update(world, wind, dt);
}

const char* RenderProfile::name(int k) {
    static const char* NAMES[] = {"sky", "clouds", "backdrop", "build", "entities", "tint+upload", "draw", "weather+fx", "overlays", "markers", "ui", "lightmap", "bloom"};
    return NAMES[k];
}

void Renderer::frame(sf::RenderTarget& out, const FrameInputs& in) {
    if (!in.sim) return;
    std::chrono::steady_clock::time_point clk;
    if (profile) clk = std::chrono::steady_clock::now();
    auto lap = [&](int k) {
        if (!profile) return;
        const auto now = std::chrono::steady_clock::now();
        profile->ms[size_t(k)] += std::chrono::duration<double, std::milli>(now - clk).count();
        clk = now;
    };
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

    // G1 lighting: the shader lights the world image; clouds and the parallax layers take its
    // colour, and storms darken the sky
    if (!lightingTried_ && shaders) {
        lightingTried_ = true;
        lighting_.init();
        bloom_.init();
    }
    bool lit = shaders && lighting_.ok();
    if (lit) {
        lightMap_.update(world, sim.nest.get());   // G2: only rebuilt when the world changed
        lit = lightMap_.ok();
        if (lit) particleSources(sim, in.realDt);   // G4
    }
    lap(11);
    weatherFx_.preFrame(weather);
    LightParams lp = lit ? Lighting::compute(hour, daylight, weather, weatherFx_.flash(), weatherFx_.flashX()) : LightParams{};
    const bool bloomOn = bloom && lit && lighting_.emissiveOk() && bloom_.ok();   // G3

    const SkyColors sky = skyAt(hour);
    const Rgb grey = shadeRgb({128, 138, 150}, 0.25 + 0.75 * daylight);
    const Rgb greyB = shadeRgb({166, 174, 184}, 0.25 + 0.75 * daylight);
    const Rgb skyTop = shadeRgb(mixRgb(sky.top, grey, cloud * 0.75), lp.skyDim);
    const Rgb skyBot = shadeRgb(mixRgb(sky.bot, greyB, cloud * 0.75), lp.skyDim);
    lp.skyColor = {float(skyBot[0] / 255), float(skyBot[1] / 255), float(skyBot[2] / 255)};   // G4: what open water reflects
    const double light = js::clamp(0.28 + 0.72 * daylight * (1 - cloud * 0.35), 0, 1) * lp.skyDim;

    const double top = cam.top();
    auto sy = [&](double wy) { return (wy - top) * z; };
    const double horizon = sy(world.surfBase);

    sf::RenderTexture& t = scene_;
    t.setView(t.getDefaultView());
    sky_.drawGradient(t, float(sy(0)), float(std::max(sy(0) + 1, horizon)), skyTop, skyBot);
    if (horizon > 0) {
        sky_.drawStars(t, z, world.surfBase, sy(0), horizon, daylight, cloud, in.realTime);
        sky_.drawSunMoon(t, hour, horizon, z, cloud);
        lap(0);
        clouds_.draw(t, cam, weather.clouds, cloud, daylight, horizon, lp.clouds);
        lap(1);
        const std::array<int, 3> bot = {js::toInt32(skyBot[0]), js::toInt32(skyBot[1]), js::toInt32(skyBot[2])};
        backdrop_.update(world, *sim.biome, sim.time.season(), bot, light);
        backdrop_.draw(t, cam, world.W, lp.backdrop);
    }
    lap(2);

    // the pixel world (tinted on the CPU without shaders)
    view.tags = lit;
    view.begin(world, sim.plants->flora, cam, sim.time.tick);
    lap(3);
    view.entityMask = lit ? 0xfeffffffu : 0xffffffffu;
    if (sim.colony) drawColony(view, *sim.colony, sprites_, roleView, z, view.lut());
    if (sim.creatures) drawCreatures(view, *sim.creatures, raiderSprites_, z, view.lut());
    lap(4);
    view.end(world, daylight, cloud, !lit);
    lap(5);
    const sf::Shader* shader = nullptr;
    if (lit) shader = lighting_.prepare(view, lightMap_, world, lp, in.realTime);
    view.draw(t, cam, shader);
    if (lit) particles_.draw(t, cam, world, &lp);
    lap(6);
    weatherFx_.draw(t, cam, view, world, weather, in.realDt, light, effects, lit ? 0.5 : 1, bloomOn, lit ? &particles_ : nullptr);
    effects.draw(t, cam);
    t.display();
    lap(7);

    // G3: what shines (with what hides it drawn black), blurred and added onto the scene, below
    // the overlays and the UI
    bool bloomed = false;
    if (bloomOn && bloom_.begin(t.getSize().x, t.getSize().y)) {
        sf::RenderTexture& e = bloom_.emissive();
        if (horizon > 0) {
            sky_.drawSunMoon(e, hour, horizon, z, cloud, true);
            clouds_.draw(e, cam, weather.clouds, cloud, daylight, horizon, sf::Color::Black);
            backdrop_.draw(e, cam, world.W, sf::Color::Black);
        }
        view.draw(e, cam, lighting_.prepareEmissive(view, lightMap_, world, lp, in.realTime));
        weatherFx_.drawEmissive(e, cam, weather);
        particles_.drawEmissive(e, cam);
        effects.drawEmissive(e, cam);
        overlays_.drawEmissive(e, cam, view, sim.colony.get(), in.realTime, uiScale);
        bloomed = true;
    }

    sf::Sprite s(t.getTexture());
    out.draw(s);
    if (bloomed) bloom_.apply(out, float(BLOOM));
    lap(12);
    overlays_.draw(out, cam, view, sim.colony.get(), sim.creatures.get(), in.realTime, uiScale, fonts_);
    lap(8);
    markers.draw(out, cam, icons_, fonts_, uiScale);
    lap(9);
    if (ui) ui(out, cam);
    lap(10);
    if (profile) profile->frames++;
}

} // namespace ant
