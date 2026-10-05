#include "app/Game.h"

#include <algorithm>
#include <cmath>
#include <filesystem>

#include "core/JsMath.h"
#include "platform/Log.h"
#include "render/Screenshot.h"
#include "sim/Data.h"
#include "sim/Nest.h"
#include "sim/Plants.h"
#include "sim/World.h"

namespace ant {

Game::Game(const CommandLine& cl) : cl_(cl) {}
Game::~Game() = default;

void Game::newWorld() {
    SimOptions o;
    o.seed = cl_.seed;
    o.biome = cl_.biome;
    sim_ = std::make_unique<Sim>(o);
    if (cl_.tick) sim_->time.tick = *cl_.tick;
    const World& w = *sim_->world;
    log::info("world {} biome={} species={} startDay={} weather={}", sim_->seed, sim_->biomeKey, sim_->speciesKey,
              sim_->startDay, sim_->weatherState);
    sim_->plants->render(sim_->time.season());

    // Initial cloud field exactly like Weather.updateClouds() fills an empty sky (M2 moves this into Weather).
    clouds_.clear();
    Rng& rng = sim_->rand;
    const int target = int(js::round(3 + cloud_ * 20));
    for (int n = 0; n < target; n++) {
        CloudInstance c;
        c.x = rng.range(-50, w.W + 50);
        c.y = rng.range(8, w.surfBase * 0.42);
        c.sprite = rng.integer(16);
        c.scale = rng.range(0.8, 1.6);
        c.speed = rng.range(0.6, 1.4);
        clouds_.push_back(c);
    }
    renderer_.attach(sim_->seed, w, *sim_->biome, focusX());
    renderer_.view.show.plan = cl_.showPlan;
    renderer_.view.show.moisture = cl_.showMoisture;
    renderer_.view.show.pher = cl_.showTrails;
}

// The camera starts on the first nest entrance (like the web renderer's attach()).
double Game::focusX() const {
    const auto& ents = sim_->nest->entrances;
    return ents.empty() ? sim_->world->W / 2.0 : double(ents[0].x);
}

FrameInputs Game::inputs(double realTime) const {
    FrameInputs in;
    in.world = sim_->world.get();
    in.flora = &sim_->plants->flora;
    in.biome = sim_->biome;
    in.time = sim_->time;
    in.cloud = cloud_;
    in.clouds = &clouds_;
    in.realTime = realTime;
    return in;
}

int Game::shot() {
    newWorld();
    sf::RenderTexture rt;
    if (!rt.resize({unsigned(cl_.shotW), unsigned(cl_.shotH)})) { log::info("FAIL shot RenderTexture"); return 3; }
    renderer_.resize(unsigned(cl_.shotW), unsigned(cl_.shotH));
    renderer_.cam.frameStart(focusX(), sim_->world->surfBase);
    if (cl_.cam) {
        renderer_.cam.x = (*cl_.cam)[0];
        renderer_.cam.y = (*cl_.cam)[1];
        renderer_.cam.zoom = (*cl_.cam)[2];
    }
    rt.clear();
    renderer_.frame(rt, inputs(0));
    rt.display();
    const auto path = std::filesystem::path(reinterpret_cast<const char8_t*>(cl_.shot->c_str()));
    const bool ok = savePng(rt, path);
    log::info("shot {} cam {:.1f},{:.1f},{} -> {}", sim_->seed, renderer_.cam.x, renderer_.cam.y, renderer_.cam.zoom, ok ? "ok" : "FAILED");
    return ok ? 0 : 2;
}

void Game::handleEvent(sf::RenderWindow& window, const sf::Event& ev) {
    Camera& cam = renderer_.cam;
    if (ev.is<sf::Event::Closed>()) { window.close(); return; }
    if (const auto* r = ev.getIf<sf::Event::Resized>()) {
        window.setView(sf::View(sf::FloatRect({0.f, 0.f}, {float(r->size.x), float(r->size.y)})));
        renderer_.resize(r->size.x, r->size.y);
        return;
    }
    if (ev.is<sf::Event::FocusLost>()) { focused_ = false; return; }
    if (ev.is<sf::Event::FocusGained>()) { focused_ = true; return; }
    if (const auto* w = ev.getIf<sf::Event::MouseWheelScrolled>()) {
        cam.zoomAt(w->position.x, w->position.y, w->delta > 0 ? 1 : -1);
        return;
    }
    if (const auto* b = ev.getIf<sf::Event::MouseButtonPressed>()) {
        // M1 has only the Inspect tool, so any button pans (later: middle/right, or left with Inspect)
        drag_ = {true, false, double(b->position.x), double(b->position.y), cam.x, cam.y};
        return;
    }
    if (ev.is<sf::Event::MouseButtonReleased>()) { drag_.on = false; return; }
    if (const auto* m = ev.getIf<sf::Event::MouseMoved>()) {
        if (!drag_.on) return;
        const double dx = m->position.x - drag_.x, dy = m->position.y - drag_.y;
        if (std::fabs(dx) + std::fabs(dy) > 4) drag_.moved = true;
        if (drag_.moved) {
            cam.x = drag_.cx - dx / cam.zoom;
            cam.y = drag_.cy - dy / cam.zoom;
            cam.clamp();
        }
        return;
    }
    // Character keys come from text input so they follow the keyboard layout (e.g. Danish).
    if (const auto* t = ev.getIf<sf::Event::TextEntered>()) {
        const char32_t c = t->unicode;
        const double cx = cam.screenW / 2.0, cy = cam.screenH / 2.0;
        if (c == U'+' || c == U'=') cam.zoomAt(cx, cy, 1);
        else if (c == U'-' || c == U'_') cam.zoomAt(cx, cy, -1);
        else if (c == U'p' || c == U'P') renderer_.view.show.plan = !renderer_.view.show.plan;
        else if (c == U'm' || c == U'M') renderer_.view.show.moisture = !renderer_.view.show.moisture;
        else if (c == U't' || c == U'T') renderer_.view.show.pher = !renderer_.view.show.pher;
        return;
    }
    if (const auto* k = ev.getIf<sf::Event::KeyPressed>()) {
        if (cl_.dev) {
            // dev: scrub the clock by an hour, new random world
            if (k->code == sf::Keyboard::Key::PageUp) sim_->time.tick += int64_t(HOUR_TICKS);
            if (k->code == sf::Keyboard::Key::PageDown) sim_->time.tick = std::max<int64_t>(0, sim_->time.tick - int64_t(HOUR_TICKS));
            if (k->code == sf::Keyboard::Key::F5) { cl_.seed.clear(); newWorld(); renderer_.resize(window.getSize().x, window.getSize().y); }
            if (k->code == sf::Keyboard::Key::PageUp || k->code == sf::Keyboard::Key::PageDown) {
                if (sim_->plants->drawnSeason != sim_->time.season()) sim_->plants->render(sim_->time.season());
                log::info("dev: day {} {}", sim_->time.day(), sim_->time.clock());
            }
        }
    }
}

void Game::panKeys(double dt) {
    if (!focused_) return;
    using K = sf::Keyboard::Key;
    Camera& cam = renderer_.cam;
    const double sp = 600 * dt / cam.zoom;
    int mx = 0, my = 0;
    if (sf::Keyboard::isKeyPressed(K::A) || sf::Keyboard::isKeyPressed(K::Left)) mx -= 1;
    if (sf::Keyboard::isKeyPressed(K::D) || sf::Keyboard::isKeyPressed(K::Right)) mx += 1;
    if (sf::Keyboard::isKeyPressed(K::W) || sf::Keyboard::isKeyPressed(K::Up)) my -= 1;
    if (sf::Keyboard::isKeyPressed(K::S) || sf::Keyboard::isKeyPressed(K::Down)) my += 1;
    if (!mx && !my) return;
    const double fast = (sf::Keyboard::isKeyPressed(K::LShift) || sf::Keyboard::isKeyPressed(K::RShift)) ? 3 : 1;
    cam.x += mx * sp * fast;
    cam.y += my * sp * fast;
    cam.clamp();
}

int Game::run() {
    newWorld();
    sf::RenderWindow window(sf::VideoMode({1600u, 900u}), "Ant Colony", sf::Style::Default, sf::State::Windowed);
    window.setVerticalSyncEnabled(true);
    renderer_.resize(window.getSize().x, window.getSize().y);
    renderer_.cam.frameStart(focusX(), sim_->world->surfBase);
    sf::Clock clock, frameClock;
    while (window.isOpen()) {
        while (const std::optional ev = window.pollEvent()) handleEvent(window, *ev);
        if (!window.isOpen()) break;
        const double dt = frameClock.restart().asSeconds();
        panKeys(dt);
        window.clear();
        renderer_.frame(window, inputs(clock.getElapsedTime().asSeconds()));
        window.display();
    }
    return 0;
}

} // namespace ant
