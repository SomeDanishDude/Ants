#include "app/Game.h"

#include <algorithm>
#include <chrono>
#include <deque>
#include <cmath>
#include <filesystem>
#include <format>

#include "core/JsMath.h"
#include "platform/Log.h"
#include "render/Screenshot.h"
#include "sim/Colony.h"
#include "sim/Creatures.h"
#include "sim/Data.h"
#include "sim/Nest.h"
#include "sim/Plants.h"
#include "sim/Weather.h"
#include "sim/World.h"

namespace ant {

namespace {
constexpr double TPS = 60;   // simulation ticks per real second at 1x
}

Game::Game(const CommandLine& cl) : cl_(cl) {
    if (!fonts_.load()) log::info("no usable system font");
    renderer_.setFonts(&fonts_);
}
Game::~Game() = default;

void Game::newWorld() {
    SimOptions o;
    o.seed = cl_.seed;
    o.biome = cl_.biome;
    o.randState = cl_.randState;
    sim_ = std::make_unique<Sim>(o);
    if (cl_.tick) sim_->time.tick = *cl_.tick;
    log::info("world {} biome={} species={} startDay={} weather={}", sim_->seed, sim_->biomeKey, sim_->speciesKey,
              sim_->startDay, sim_->weather->def().key);
    if (cl_.weather) {
        if (const auto s = weatherFromKey(*cl_.weather)) sim_->weather->force(*s, 1.0);   // a whole day, for screenshots/tests
        else log::info("unknown weather {}", *cl_.weather);
    }
    sim_->plants->render(sim_->time.season());
    renderer_.attach(*sim_, focusX());
    director_.toggle(false);
    follow_.reset();
    renderer_.view.show.plan = cl_.showPlan;
    renderer_.view.show.moisture = cl_.showMoisture;
    renderer_.view.show.pher = cl_.showTrails;
    renderer_.roleView = RoleView(cl_.roles);
    acc_ = 0;
}

// The camera starts on the first nest entrance (like the web renderer's attach()).
double Game::focusX() const {
    const auto& ents = sim_->nest->entrances;
    return ents.empty() ? sim_->world->W / 2.0 : double(ents[0].x);
}

FrameInputs Game::inputs(double realTime, double realDt) const {
    FrameInputs in;
    in.sim = sim_.get();
    in.realTime = realTime;
    in.realDt = realDt;
    return in;
}

void Game::advance(double dt) {
    acc_ += dt * TPS * speed_;
    const auto t0 = std::chrono::steady_clock::now();
    while (acc_ >= 1) {
        sim_->tick();
        acc_ -= 1;
        // keep the frame responsive: drop the backlog after 24 ms of simulation
        if (std::chrono::steady_clock::now() - t0 > std::chrono::milliseconds(24)) { acc_ = 0; break; }
    }
}

// Sim -> presentation messages: effects, event markers, the director. M5 adds notices and banners.
void Game::drainOutbox() {
    for (const SimEvent& ev : sim_->outbox) {
        switch (ev.kind) {
            case SimEvent::Kind::Effect: {
                Effect e;
                e.kind = ev.a == "soul" ? Effect::Kind::Soul : Effect::Kind::Ring;
                e.x = ev.x; e.y = ev.y; e.t = ev.life; e.T = ev.life;
                if (ev.r0 > 0) e.r0 = ev.r0;
                e.color = ev.color;
                renderer_.effects.add(e);
                break;
            }
            case SimEvent::Kind::WeatherChanged:
                log::info("weather: {} (was {}){}", ev.a, ev.b, ev.forced ? " [forced]" : "");
                break;
            case SimEvent::Kind::StormWarning:
                log::info("storm warning: {} is coming", ev.a);
                break;
            case SimEvent::Kind::Lightning:
                log::info("lightning at {},{}", ev.x, ev.y);
                break;
            case SimEvent::Kind::Story:
                renderer_.markers.add(ev.entry, ev.label);
                director_.onStory(ev.entry, nowMs());
                log::info("story day {} {}: {}", ev.entry.day, ev.entry.clock, ev.entry.text);
                break;
            default:
                log::info("event: {}", ev.text);
                break;
        }
    }
    sim_->outbox.clear();
}

std::string Game::title() const {
    const Weather& w = *sim_->weather;
    static const char* SEASONS[] = {"Spring", "Summer", "Autumn", "Winter"};
    const std::string spd = speed_ == 0 ? "paused" : std::format("{}x", speed_);
    std::string colony;
    if (const Colony* col = sim_->colony.get()) {
        int broodN = 0;
        for (const auto& b : col->brood) if (b->alive) broodN++;
        colony = std::format(" - {} ants, {} brood, food {}, nest {}%", col->population(), broodN, col->foodUnits, int(js::round(sim_->nest->pct * 100)));
    }
    const std::string director = director_.on ? " - director: " + director_.reason : "";
    return std::format("Ant Colony - Day {} {} - {} - {} {:.0f}C - {}{} - roles: {}{}", sim_->dayNumber(), sim_->time.clock(),
                       SEASONS[sim_->time.season()], w.label(), w.temp, spd, colony, roleViewLabel(renderer_.roleView), director);
}

double Game::nowMs() const { return clock_.getElapsedTime().asSeconds() * 1000.0; }

// Panning by hand hands the camera back to the player.
void Game::stopFollowing() {
    follow_.reset();
    director_.toggle(false);
}

// The director (and later the inspector's Follow) steers the camera smoothly toward its target.
void Game::updateFollow() {
    if (director_.on) follow_ = director_.frame(*sim_, nowMs());
    if (!follow_) return;
    double fx = follow_->x, fy = follow_->y;
    if (follow_->kind == FollowRef::Kind::Ant) {
        const Ant* a = sim_->colony ? sim_->colony->antById(follow_->id) : nullptr;
        if (!a || !a->alive) { follow_.reset(); return; }
        fx = a->x; fy = a->y;
    } else if (follow_->kind == FollowRef::Kind::Creature) {
        const Creature* c = sim_->creatures ? sim_->creatures->byId(follow_->id) : nullptr;
        if (!c || !c->alive) { follow_.reset(); return; }
        fx = c->x; fy = c->y;
    }
    Camera& cam = renderer_.cam;
    cam.x += (fx - cam.x) * 0.15;
    cam.y += (fy - cam.y) * 0.15;
    cam.clamp();
}

void Game::setSpeed(int s) {
    if (s > 0) lastSpeed_ = s;
    speed_ = s;
}

int Game::shot() {
    newWorld();
    // run; with --until, stop as soon as a visitor of that kind turns up on its own (nothing is spawned)
    const auto untilType = cl_.until ? creatureFromKey(*cl_.until) : std::nullopt;
    const Creature* found = nullptr;
    int ran = 0;
    std::deque<std::pair<int, SimEvent>> recent;   // only the last 600 ticks' stories become markers
    for (; ran < cl_.runTicks && !found; ran++) {
        sim_->tick();
        for (SimEvent& ev : sim_->outbox) recent.push_back({ran, std::move(ev)});
        sim_->outbox.clear();
        while (!recent.empty() && recent.front().first < ran - 600) recent.pop_front();
        if (untilType && sim_->creatures)
            for (const Creature& c : sim_->creatures->list)
                if (c.alive && c.type == *untilType && sim_->world->inb(int(c.x), int(c.y))) { found = &c; break; }
    }
    // --after: keep going a while once it has turned up (it lives by id; the list may change)
    const int foundId = found ? found->id : 0;
    for (int k = 0; k < cl_.afterTicks && foundId; k++, ran++) {
        sim_->tick();
        for (SimEvent& ev : sim_->outbox) recent.push_back({ran, std::move(ev)});
        sim_->outbox.clear();
        while (!recent.empty() && recent.front().first < ran - 600) recent.pop_front();
        const Creature* c = sim_->creatures->byId(foundId);
        if (!c || !c->alive) break;
    }
    for (auto& [tick, ev] : recent) sim_->outbox.push_back(std::move(ev));
    drainOutbox();
    sf::RenderTexture rt;
    if (!rt.resize({unsigned(cl_.shotW), unsigned(cl_.shotH)})) { log::info("FAIL shot RenderTexture"); return 3; }
    renderer_.resize(unsigned(cl_.shotW), unsigned(cl_.shotH));
    renderer_.cam.frameStart(focusX(), sim_->world->surfBase);
    if (const Creature* c = foundId ? sim_->creatures->byId(foundId) : nullptr) {
        renderer_.cam.x = c->x;
        renderer_.cam.y = c->y;
        renderer_.cam.zoom = 5;
    }
    if (cl_.cam) {
        renderer_.cam.x = (*cl_.cam)[0];
        renderer_.cam.y = (*cl_.cam)[1];
        renderer_.cam.zoom = (*cl_.cam)[2];
    }
    // Let falling rain/snow fill the view first (drops spawn at the top and need ~100 frames to land).
    const int warmup = sim_->weather->rain > 0.02 ? 150 : 40;   // (markers fade in over ~35 frames)
    for (int f = 0; f <= warmup; f++) {
        rt.clear();
        renderer_.frame(rt, inputs(f / 60.0, 1.0 / 60));
    }
    rt.display();
    const auto path = std::filesystem::path(reinterpret_cast<const char8_t*>(cl_.shot->c_str()));
    const bool ok = savePng(rt, path);
    log::info("shot {} after {} ticks ({}) cam {:.1f},{:.1f},{} -> {}", sim_->seed, ran, title(), renderer_.cam.x,
              renderer_.cam.y, renderer_.cam.zoom, ok ? "ok" : "FAILED");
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
        // only the Inspect tool exists so far, so any button pans (later: middle/right, or left with Inspect)
        drag_ = {true, false, double(b->position.x), double(b->position.y), cam.x, cam.y};
        return;
    }
    if (ev.is<sf::Event::MouseButtonReleased>()) { drag_.on = false; return; }
    if (const auto* m = ev.getIf<sf::Event::MouseMoved>()) {
        if (!drag_.on) return;
        const double dx = m->position.x - drag_.x, dy = m->position.y - drag_.y;
        if (std::fabs(dx) + std::fabs(dy) > 4) drag_.moved = true;
        if (drag_.moved) {
            stopFollowing();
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
        static const int SPEEDS[] = {1, 2, 4, 8, 16, 32};
        if (c == U'+' || c == U'=') cam.zoomAt(cx, cy, 1);
        else if (c == U'-' || c == U'_') cam.zoomAt(cx, cy, -1);
        else if (c == U'p' || c == U'P') renderer_.view.show.plan = !renderer_.view.show.plan;
        else if (c == U'm' || c == U'M') renderer_.view.show.moisture = !renderer_.view.show.moisture;
        else if (c == U't' || c == U'T') renderer_.view.show.pher = !renderer_.view.show.pher;
        else if (c == U'r' || c == U'R') renderer_.roleView = RoleView((int(renderer_.roleView) + 1) % 3);
        else if (c == U'o' || c == U'O') { if (!director_.toggle()) follow_.reset(); }
        else if (c == U' ') setSpeed(speed_ == 0 ? lastSpeed_ : 0);
        else if (c >= U'1' && c <= U'6') setSpeed(SPEEDS[c - U'1']);
        return;
    }
    if (const auto* k = ev.getIf<sf::Event::KeyPressed>()) {
        if (!cl_.dev) return;
        using K = sf::Keyboard::Key;
        // dev: scrub the clock by an hour, force the next weather state, new random world
        if (k->code == K::PageUp) sim_->time.tick += int64_t(HOUR_TICKS);
        if (k->code == K::PageDown) sim_->time.tick = std::max<int64_t>(0, sim_->time.tick - int64_t(HOUR_TICKS));
        if (k->code == K::PageUp || k->code == K::PageDown) log::info("dev: day {} {}", sim_->time.day(), sim_->time.clock());
        if (k->code == K::F6) {
            const auto s = WeatherState((int(sim_->weather->state) + 1) % int(WeatherState::Count));
            sim_->weather->force(s);
        }
        if (k->code == K::F5) { cl_.seed.clear(); cl_.weather.reset(); newWorld(); renderer_.resize(window.getSize().x, window.getSize().y); }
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
    stopFollowing();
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
    sf::Clock frameClock;
    double titleT = 1;
    while (window.isOpen()) {
        while (const std::optional ev = window.pollEvent()) handleEvent(window, *ev);
        if (!window.isOpen()) break;
        const double dt = std::min(0.1, double(frameClock.restart().asSeconds()));
        advance(dt);
        drainOutbox();
        updateFollow();
        panKeys(dt);
        window.clear();
        renderer_.frame(window, inputs(clock_.getElapsedTime().asSeconds(), dt));
        window.display();
        titleT += dt;
        if (titleT > 0.25) { titleT = 0; window.setTitle(title()); }   // M5: the clock card replaces this
    }
    return 0;
}

} // namespace ant
