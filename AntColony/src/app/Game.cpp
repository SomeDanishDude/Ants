#include "app/Game.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <deque>
#include <filesystem>
#include <format>

#include <windows.h>
#include <GL/gl.h>

#include "core/JsMath.h"
#include "core/Sampler.h"
#include "io/SaveContainer.h"
#include "platform/FileDialog.h"
#include "platform/Log.h"
#include "platform/Win32.h"
#include "render/Screenshot.h"
#include "sim/Colony.h"
#include "sim/Commands.h"
#include "sim/Creatures.h"
#include "sim/Data.h"
#include "sim/Nest.h"
#include "sim/Plants.h"
#include "sim/Weather.h"
#include "sim/World.h"

namespace ant {

namespace {
constexpr double TPS = 60;              // simulation ticks per real second at 1x
constexpr double AUTOSAVE_SECONDS = 120;
constexpr int SPEEDS[] = {1, 2, 4, 8, 16, 32};

std::filesystem::path utf8Path(const std::string& s) { return std::filesystem::path(reinterpret_cast<const char8_t*>(s.c_str())); }

std::string lower(std::string s) {
    for (auto& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
} // namespace

Game::Game(const CommandLine& cl) : cl_(cl) {
#ifdef _DEBUG
    cl_.dev = true;
#endif
    if (!fonts_.load()) log::info("no usable system font");
    log::info("fonts: {}", fonts_.describe());
    renderer_.setFonts(&fonts_);
    renderer_.shaders = !cl_.noShaders;
    renderer_.bloom = !cl_.noBloom;
    painter_ = std::make_unique<ui::Painter>(fonts_, renderer_.icons());
    ctx_ = std::make_unique<ui::Context>(*painter_);
    screens_ = std::make_unique<ui::GameUi>(*this, *ctx_);
    renderer_.ui = [this](sf::RenderTarget& t, const Camera&) { ctx_->render(t, renderer_.icons().texture(), ui::Layer::World, ui::Layer::Tooltip); };
}

Game::~Game() = default;

// ---- worlds ----------------------------------------------------------------------------------------

void Game::start(std::unique_ptr<Sim> sim, bool demo) {
    sim_ = std::move(sim);
    sim_->outbox.clear();
    renderer_.attach(*sim_, focusX());
    follow_.reset();
    selection_ = {};
    director_.toggle(false);
    demo_ = demo;
    acc_ = 0;
    screens_->resetForWorld();
    log::info("world {} biome={} species={} day {} demo={}", sim_->seed, sim_->biomeKey, sim_->speciesKey, sim_->dayNumber(), demo);
    if (!demo) {
        hideMenu();
        setSpeed(1);
        autosaveT_ = 0;
        const Species& s = *sim_->species;
        screens_->notice(std::format("Welcome to the {}. Your {} colony has {} workers and a queen.", lower(sim_->biome->name), lower(s.name),
                                     sim_->colony ? sim_->colony->workers() : 0), StoryKind::Good);
        screens_->notice("Tab opens the colony panel. Hover anything to inspect it.", StoryKind::Info);
    }
}

void Game::newDemoWorld() { start(std::make_unique<Sim>(SimOptions{}), true); }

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

void Game::setSpeed(int s) {
    if (s > 0) lastSpeed_ = s;
    speed_ = s;
}

void Game::advance(double dt) {
    const int spd = menuOpen_ ? 1 : speed_;   // the demo world behind the menu runs at 1x
    acc_ += dt * TPS * spd;
    const auto t0 = std::chrono::steady_clock::now();
    while (acc_ >= 1) {
        sim_->tick();
        acc_ -= 1;
        ticks_++;
        // keep the frame responsive: drop the backlog after 24 ms of simulation
        if (std::chrono::steady_clock::now() - t0 > std::chrono::milliseconds(24)) { acc_ = 0; break; }
    }
}

// Sim -> presentation: effects, markers, the director, notices and banners.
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
            case SimEvent::Kind::Story:
                renderer_.markers.add(ev.entry, ev.label);
                director_.onStory(ev.entry, nowMs());
                if (!demo_) log::info("story day {} {}: {}", ev.entry.day, ev.entry.clock, ev.entry.text);
                break;
            default: break;
        }
        screens_->onSimEvent(ev);
    }
    sim_->outbox.clear();
}

double Game::nowMs() const { return clock_.getElapsedTime().asSeconds() * 1000.0; }

// ---- camera, selection, director ---------------------------------------------------------------------

void Game::stopFollowing() {
    follow_.reset();
    director_.toggle(false);
}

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

// Jump the camera to a world position and flash a ring there.
void Game::lookAt(double x, double y) {
    if (director_.on) director_.toggle(false);
    follow_.reset();
    Camera& cam = renderer_.cam;
    cam.x = x;
    cam.y = y;
    if (cam.zoom < 4) cam.zoom = 4;
    cam.clamp();
    Effect e;
    e.kind = Effect::Kind::Ring;
    e.x = x; e.y = y; e.t = 40; e.T = 40; e.r0 = 4;
    e.color = 0xE68CE1FFu;   // rgba(255,225,140,0.9) as 0xAABBGGRR
    renderer_.effects.add(e);
}

void Game::toggleDirector() {
    const bool on = director_.toggle();
    if (!on) follow_.reset();
    screens_->notice(on ? "{icon:camera} Director camera on: it will follow whatever is most interesting. Pan or press O to stop."
                        : "{icon:camera} Director camera off.");
}

const Ant* Game::selectedAnt() const {
    if (selection_.kind != Selection::Kind::Ant || !sim_ || !sim_->colony) return nullptr;
    const Ant* a = sim_->colony->antById(selection_.id);
    return a && a->alive ? a : nullptr;
}

const Creature* Game::selectedCreature() const {
    if (selection_.kind != Selection::Kind::Creature || !sim_ || !sim_->creatures) return nullptr;
    const Creature* c = sim_->creatures->byId(selection_.id);
    return c && c->alive ? c : nullptr;
}

void Game::clearSelection() {
    if (followingSelection()) follow_.reset();
    selection_ = {};
}

bool Game::followingSelection() const {
    if (!follow_ || selection_.kind == Selection::Kind::None) return false;
    const auto k = selection_.kind == Selection::Kind::Ant ? FollowRef::Kind::Ant : FollowRef::Kind::Creature;
    return follow_->kind == k && follow_->id == selection_.id;
}

void Game::toggleFollowSelection() {
    if (followingSelection()) { follow_.reset(); return; }
    if (selectedAnt()) follow_ = FollowRef{FollowRef::Kind::Ant, selection_.id};
    else if (selectedCreature()) follow_ = FollowRef{FollowRef::Kind::Creature, selection_.id};
    if (follow_ && director_.on) director_.toggle(false);
}

void Game::select(int x, int y) {
    selection_ = {};
    if (Ant* a = sim_->colony ? sim_->colony->antAt(x, y, 3) : nullptr) selection_ = {Selection::Kind::Ant, a->id};
    else if (Creature* c = sim_->creatures ? sim_->creatures->at(x, y, 6) : nullptr) selection_ = {Selection::Kind::Creature, c->id};
    if (selection_.kind == Selection::Kind::None && !director_.on) follow_.reset();
}

// ---- menu --------------------------------------------------------------------------------------------

void Game::showMenu() {
    menuOpen_ = true;
    screens_->setHidden(true);
    continueInfo_ = SaveWorker::readAutosaveInfo();
}

void Game::hideMenu() {
    if (!sim_) return;
    menuOpen_ = false;
    screens_->setHidden(false);
    ctx_->clearFocus();
}

void Game::playThisWorld() { start(std::move(sim_), false); }

void Game::rollAnother() {
    later([this] {
        newDemoWorld();
        showMenu();
    });
}

void Game::generateWorld(const SimOptions& o) {
    later([this, o] {
        try {
            start(std::make_unique<Sim>(o), false);
        } catch (const std::exception& e) {
            log::info("world generation failed: {}", e.what());
            screens_->notice(std::string("World generation failed: ") + e.what(), StoryKind::Bad);
        }
    });
}

void Game::loadBytes(const std::vector<uint8_t>& bytes, const std::string& what) {
    io::LoadResult r = io::load(bytes);
    for (const auto& n : r.notes) log::info("import: {}", n);
    const bool web = r.version == 1;
    start(std::move(r.sim), false);
    if (web) {
        screens_->notice("Save file imported from the web version. From now on it is saved in the native format.", StoryKind::Good);
        autosave();   // re-save natively right away
    } else {
        screens_->notice(what, StoryKind::Good);
    }
}

void Game::continueSave() {
    later([this] {
        const auto path = SaveWorker::autosavePath();
        try {
            loadBytes(io::readFile(path), "Welcome back to your colony.");
        } catch (const std::exception& e) {
            log::info("continue failed: {}", e.what());
            // fall back to the previous autosave
            auto prev = path;
            prev += L".prev";
            try {
                loadBytes(io::readFile(prev), "Welcome back to your colony.");
                screens_->notice(std::string("The latest autosave could not be read (") + e.what() + "), so the one before it was loaded.", StoryKind::Bad);
            } catch (const std::exception&) {
                screens_->notice(std::string("Could not load the save: ") + e.what(), StoryKind::Bad);
            }
        }
    });
}

void Game::importSave() {
    const auto path = dialog::openSave(window_ ? window_->getNativeHandle() : nullptr);
    if (!path) return;
    later([this, p = *path] {
        try {
            loadBytes(io::readFile(p), "Save file imported.");
        } catch (const std::exception& e) {
            log::info("import {} failed: {}", p.string(), e.what());
            screens_->notice(std::string("That file could not be read: ") + e.what(), StoryKind::Bad);
        }
    });
}

void Game::exportSave() {
    if (!sim_ || demo_) return;
    const std::string name = std::format("ant-colony-{}-day{}.antsave", sim_->seed, sim_->dayNumber());
    const auto path = dialog::saveAs(window_ ? window_->getNativeHandle() : nullptr, utf8Path(name).wstring());
    if (!path) return;
    io::Snapshot snap = io::snapshot(*sim_);
    saver_.submit(snap, SaveWorker::autosavePath(), true);
    saver_.submit(std::move(snap), *path, false);
}

void Game::saveNow() {
    if (!sim_ || demo_) return;
    saver_.submit(io::snapshot(*sim_), SaveWorker::autosavePath(), true);
    screens_->notice("Game saved.", StoryKind::Good);
}

void Game::autosave(bool sync) {
    if (!sim_ || demo_) return;
    if (sync) saver_.saveNow(io::snapshot(*sim_), SaveWorker::autosavePath(), true);
    else saver_.submit(io::snapshot(*sim_), SaveWorker::autosavePath(), true);
    autosaveT_ = 0;
}

void Game::pollSaves() {
    while (auto d = saver_.poll()) {
        if (!d->ok) screens_->notice("Saving failed: " + d->error, StoryKind::Bad);
        else if (!d->autosave) screens_->notice("Exported " + d->path.filename().string() + ".", StoryKind::Good);
    }
}

// ---- window ------------------------------------------------------------------------------------------

void Game::toggleFullscreen() {
    if (!window_) return;
    fullscreen_ = !fullscreen_;
    win32::setBorderlessFullscreen(window_->getNativeHandle(), fullscreen_);
}

// ---- input -------------------------------------------------------------------------------------------

void Game::applyTool(double wx, double wy, bool first) {
    ui::GameUi& s = *screens_;
    switch (s.tool) {
        case ui::Tool::Plan: cmd::planTunnel(*sim_, wx, wy, s.brush); break;
        case ui::Tool::Unplan: cmd::cancelPlan(*sim_, wx, wy, s.brush); break;
        case ui::Tool::Chamber: {
            if (!first) break;
            if (const Chamber* c = cmd::placeChamber(*sim_, s.chamberType, wx, wy, s.chamberSize))
                s.notice(std::string(chamberInfo(c->type).name) + " planned. Connect it to the nest with a tunnel (B).", StoryKind::Good);
            else
                s.notice("Can't place a chamber there (rock, roots, too shallow, too close to another chamber, or below the water table).", StoryKind::Bad);
            break;
        }
        default: break;
    }
}

void Game::worldKey(char32_t c) {
    ui::GameUi& s = *screens_;
    Camera& cam = renderer_.cam;
    const double cx = cam.screenW / 2.0, cy = cam.screenH / 2.0;
    const char32_t k = c >= U'A' && c <= U'Z' ? c - U'A' + U'a' : c;
    if (k == U' ') setSpeed(speed_ == 0 ? lastSpeed_ : 0);
    else if (k >= U'1' && k <= U'6') setSpeed(SPEEDS[k - U'1']);
    else if (k == U'+' || k == U'=') cam.zoomAt(cx, cy, 1);
    else if (k == U'-' || k == U'_') cam.zoomAt(cx, cy, -1);
    else if (k == U'h') s.setHidden(!s.hidden);
    else if (k == U'p') { renderer_.view.show.plan = !renderer_.view.show.plan; s.planLocked = renderer_.view.show.plan; }
    else if (k == U'm') renderer_.view.show.moisture = !renderer_.view.show.moisture;
    else if (k == U't') renderer_.view.show.pher = !renderer_.view.show.pher;
    else if (k == U'r') s.cycleRoles();
    else if (k == U'o') toggleDirector();
    else if (k == U'v') {
        if (follow_) follow_.reset();
        else toggleFollowSelection();
    }
    else if (k == U'i') s.setTool(ui::Tool::Inspect);
    else if (k == U'b') s.setTool(ui::Tool::Plan);
    else if (k == U'c') s.setTool(ui::Tool::Chamber);
    else if (k == U'x') s.setTool(ui::Tool::Unplan);
}

void Game::worldKeyCode(const sf::Event::KeyPressed& k) {
    using K = sf::Keyboard::Key;
    if (k.code == K::Tab) { screens_->togglePanel(); return; }
    if (k.code == K::Escape) {
        // first clears the tool, selection and camera follow (like the web version); with nothing to clear it opens the menu
        const bool anything = screens_->tool != ui::Tool::Inspect || selection_.kind != Selection::Kind::None || follow_ || director_.on;
        if (!anything) { showMenu(); return; }
        screens_->setTool(ui::Tool::Inspect);
        selection_ = {};
        stopFollowing();
        return;
    }
    if (!cl_.dev) return;
    // dev: scrub the clock by an hour, force the next weather state, lightning at the camera, new random world
    if (k.code == K::PageUp) sim_->time.tick += int64_t(HOUR_TICKS);
    if (k.code == K::PageDown) sim_->time.tick = std::max<int64_t>(0, sim_->time.tick - int64_t(HOUR_TICKS));
    if (k.code == K::PageUp || k.code == K::PageDown) log::info("dev: day {} {}", sim_->time.day(), sim_->time.clock());
    if (k.code == K::F6) sim_->weather->force(WeatherState((int(sim_->weather->state) + 1) % int(WeatherState::Count)));
    if (k.code == K::F7) sim_->weather->strike(std::clamp(int(renderer_.cam.x), 0, sim_->world->W - 1));
    if (k.code == K::F5) generateWorld(SimOptions{});
}

void Game::handleEvent(const sf::Event& ev) {
    ui::Input& in = ctx_->in;
    const float s = uiScale();
    Camera& cam = renderer_.cam;
    if (ev.is<sf::Event::Closed>()) {
        // remember the placement while the window still exists
        win32::readPlacement(window_->getNativeHandle(), settings_.window);
        settings_.window.fullscreen = fullscreen_;
        window_->close();
        return;
    }
    if (const auto* r = ev.getIf<sf::Event::Resized>()) {
        window_->setView(sf::View(sf::FloatRect({0.f, 0.f}, {float(r->size.x), float(r->size.y)})));
        renderer_.resize(r->size.x, r->size.y);
        renderer_.uiScale = win32::dpiScale(window_->getNativeHandle());
        return;
    }
    if (ev.is<sf::Event::FocusLost>()) { focused_ = false; in.down = false; drag_.on = false; painting_ = false; return; }
    if (ev.is<sf::Event::FocusGained>()) { focused_ = true; return; }
    if (ev.is<sf::Event::MouseLeft>()) { mouseInside_ = false; in.inside = false; return; }
    if (ev.is<sf::Event::MouseEntered>()) { mouseInside_ = true; in.inside = true; return; }

    if (const auto* m = ev.getIf<sf::Event::MouseMoved>()) {
        mouseX_ = m->position.x; mouseY_ = m->position.y; mouseInside_ = true;
        in.mx = float(m->position.x) / s; in.my = float(m->position.y) / s; in.inside = true;
        if (drag_.on) {
            const double dx = m->position.x - drag_.x, dy = m->position.y - drag_.y;
            if (std::fabs(dx) + std::fabs(dy) > 4) drag_.moved = true;
            if (drag_.moved) {
                stopFollowing();
                cam.x = drag_.cx - dx / cam.zoom;
                cam.y = drag_.cy - dy / cam.zoom;
                cam.clamp();
            }
        }
        return;
    }
    if (const auto* b = ev.getIf<sf::Event::MouseButtonPressed>()) {
        mouseX_ = b->position.x; mouseY_ = b->position.y; mouseInside_ = true;
        in.mx = float(b->position.x) / s; in.my = float(b->position.y) / s; in.inside = true;
        const bool overUi = ctx_->overUi(float(b->position.x), float(b->position.y)) || menuOpen_;
        if (b->button == sf::Mouse::Button::Left) { in.pressed = true; in.down = true; }
        if (overUi || !sim_) return;
        const ui::Tool tool = screens_->tool;
        if (b->button == sf::Mouse::Button::Middle || b->button == sf::Mouse::Button::Right ||
            (b->button == sf::Mouse::Button::Left && tool == ui::Tool::Inspect)) {
            drag_ = {true, false, int(b->button), double(b->position.x), double(b->position.y), cam.x, cam.y};
            return;
        }
        if (b->button == sf::Mouse::Button::Left) {
            painting_ = true;
            const auto w = cam.screenToWorld(b->position.x, b->position.y);
            applyTool(w[0], w[1], true);
        }
        return;
    }
    if (const auto* b = ev.getIf<sf::Event::MouseButtonReleased>()) {
        mouseX_ = b->position.x; mouseY_ = b->position.y;
        in.mx = float(b->position.x) / s; in.my = float(b->position.y) / s;
        if (b->button == sf::Mouse::Button::Left) { in.released = true; in.down = false; }
        if (drag_.on) {
            if (!drag_.moved && drag_.button == int(sf::Mouse::Button::Left) && sim_) {
                const auto w = cam.screenToWorld(b->position.x, b->position.y);
                select(int(std::floor(w[0])), int(std::floor(w[1])));
            }
            drag_.on = false;
        }
        painting_ = false;
        return;
    }
    if (const auto* w = ev.getIf<sf::Event::MouseWheelScrolled>()) {
        if (w->wheel != sf::Mouse::Wheel::Vertical) return;
        if (ctx_->overUi(float(w->position.x), float(w->position.y)) || menuOpen_) { in.wheel += w->delta; return; }
        cam.zoomAt(w->position.x, w->position.y, w->delta > 0 ? 1 : -1);
        return;
    }
    // Character keys come from text input so they follow the keyboard layout (e.g. Danish).
    if (const auto* t = ev.getIf<sf::Event::TextEntered>()) {
        if (ctx_->typing()) { in.chars += t->unicode; return; }
        if (menuOpen_ || !sim_ || t->unicode < 32) return;
        worldKey(t->unicode);
        return;
    }
    if (const auto* k = ev.getIf<sf::Event::KeyPressed>()) {
        using K = sf::Keyboard::Key;
        if (k->code == K::F11) { toggleFullscreen(); return; }
        if (ctx_->typing()) { in.keys.push_back({k->code, k->control, k->shift}); return; }
        if (menuOpen_) {
            if (k->code == K::Escape && sim_ && !demo_) hideMenu();
            return;
        }
        if (sim_) worldKeyCode(*k);
    }
}

void Game::panKeys(double dt) {
    if (!focused_ || ctx_->typing() || menuOpen_) return;
    using K = sf::Keyboard::Key;
    using S = sf::Keyboard::Scan;
    Camera& cam = renderer_.cam;
    const double sp = 600 * dt / cam.zoom * uiScale();
    int mx = 0, my = 0;
    // physical key positions (scancodes): W A S D sit in the same place on every layout
    if (sf::Keyboard::isKeyPressed(S::A) || sf::Keyboard::isKeyPressed(K::Left)) mx -= 1;
    if (sf::Keyboard::isKeyPressed(S::D) || sf::Keyboard::isKeyPressed(K::Right)) mx += 1;
    if (sf::Keyboard::isKeyPressed(S::W) || sf::Keyboard::isKeyPressed(K::Up)) my -= 1;
    if (sf::Keyboard::isKeyPressed(S::S) || sf::Keyboard::isKeyPressed(K::Down)) my += 1;
    if (!mx && !my) return;
    stopFollowing();
    const double fast = (sf::Keyboard::isKeyPressed(K::LShift) || sf::Keyboard::isKeyPressed(K::RShift)) ? 3 : 1;
    cam.x += mx * sp * fast;
    cam.y += my * sp * fast;
    cam.clamp();
}

// Brush / chamber preview under the mouse, and the selection ring (canvas pixels like the web).
void Game::drawCursor() {
    if (menuOpen_ || !mouseInside_ || screens_->hidden || !sim_) return;
    ctx_->layer(ui::Layer::World);
    ui::Painter& p = *painter_;
    const float s = uiScale();
    const Camera& cam = renderer_.cam;
    const double z = cam.zoom;
    const auto w = cam.screenToWorld(mouseX_, mouseY_);
    const auto sc = cam.worldToScreen(std::floor(w[0]) + 0.5, std::floor(w[1]) + 0.5);
    const float sx = float(sc[0]) / s, sy = float(sc[1]) / s;
    const float lw = 1, dash = 4 / s;
    const ui::Tool tool = screens_->tool;
    if (!ctx_->overUi(float(mouseX_), float(mouseY_))) {
        if (tool == ui::Tool::Plan || tool == ui::Tool::Unplan) {
            const double rad = (tool == ui::Tool::Plan ? cmd::planRadius(screens_->brush) : screens_->brush) * z + z / 2;
            p.ring(sx, sy, float(rad) / s, lw, tool == ui::Tool::Unplan ? ui::theme::rgba(255, 120, 100, 0.9f) : ui::theme::rgba(255, 240, 200, 0.9f), dash);
        } else if (tool == ui::Tool::Chamber) {
            const int* size = cmd::CHAMBER_SIZES[screens_->chamberSize];
            const float rx = float(size[0] * z) / s, ry = float(size[1] * z) / s;
            const sf::Color c = ui::theme::rgba(255, 240, 200, 0.9f);
            const float PI = 3.14159265f;
            p.ellipseArc(sx, sy, rx, ry, PI, 2 * PI, lw, c, dash);
            const float floorY = sy + ry * 0.55f;
            p.line(sx + rx, sy, sx + rx, floorY, lw, c);
            p.line(sx + rx, floorY, sx - rx, floorY, lw, c);
            p.line(sx - rx, floorY, sx - rx, sy, lw, c);
        }
    }
    double ax = 0, ay = 0;
    bool any = false;
    if (const Ant* a = selectedAnt()) { ax = a->x; ay = a->y; any = true; }
    else if (const Creature* c = selectedCreature()) { ax = c->x; ay = c->y; any = true; }
    if (any) {
        const auto ss = cam.worldToScreen(ax + 0.5, ay + 0.5);
        p.ring(float(ss[0]) / s, float(ss[1]) / s, float(std::max(10.0, 6 * z)) / s, lw, ui::theme::rgba(255, 220, 120, 0.95f));
    }
}

void Game::buildUi(float dt, double time) {
    const float s = uiScale();
    ctx_->beginFrame(s, float(renderer_.cam.screenW) / s, float(renderer_.cam.screenH) / s, time, dt);
    // hovering the world (not the UI, not while dragging or painting) shows the cell tooltip
    std::optional<std::array<double, 2>> hover;
    if (sim_ && !menuOpen_ && mouseInside_ && !drag_.on && !painting_ && !ctx_->overUi(float(mouseX_), float(mouseY_)))
        hover = renderer_.cam.screenToWorld(mouseX_, mouseY_);
    screens_->setWorldHover(hover, float(mouseX_) / s, float(mouseY_) / s);
    drawCursor();
    screens_->frame(dt);
    ctx_->endFrame();
}

// ---- main loop -----------------------------------------------------------------------------------------

int Game::run() {
    settings_ = Settings::load();
    continueInfo_ = SaveWorker::readAutosaveInfo();
    sf::ContextSettings cs;
    cs.antiAliasingLevel = 4;
    const WindowState ws = settings_.window;
    sf::RenderWindow window(sf::VideoMode({unsigned(std::max(640, ws.w)), unsigned(std::max(400, ws.h))}), "Ant Colony", sf::Style::Default,
                            sf::State::Windowed, cs);
    window_ = &window;
    window.setVerticalSyncEnabled(true);
    window.setKeyRepeatEnabled(true);
    const sf::WindowHandle hwnd = window.getNativeHandle();
    win32::setAppIcon(hwnd);
    win32::applyPlacement(hwnd, ws);
    if (ws.fullscreen) toggleFullscreen();
    renderer_.uiScale = win32::dpiScale(hwnd);
    renderer_.resize(window.getSize().x, window.getSize().y);
    window.setView(sf::View(sf::FloatRect({0.f, 0.f}, sf::Vector2f(window.getSize()))));
    log::info("window {}x{} dpi scale {:.2f} aa {}", window.getSize().x, window.getSize().y, renderer_.uiScale, window.getSettings().antiAliasingLevel);

    // first world: --load / --seed open a game directly; otherwise a random world plays behind the menu
    try {
        if (cl_.load) loadBytes(io::readFile(utf8Path(*cl_.load)), "Save loaded.");
        else if (!cl_.seed.empty()) {
            SimOptions o;
            o.seed = cl_.seed; o.biome = cl_.biome; o.randState = cl_.randState;
            start(std::make_unique<Sim>(o), false);
        }
    } catch (const std::exception& e) {
        log::info("could not open the requested world: {}", e.what());
    }
    if (!sim_) { newDemoWorld(); showMenu(); }

    sf::Clock frameClock;
    while (window.isOpen()) {
        while (const std::optional ev = window.pollEvent()) handleEvent(*ev);
        if (!window.isOpen()) break;
        const double dt = std::min(0.1, double(frameClock.restart().asSeconds()));
        // minimized: pause, save once, and don't spin
        const bool mini = win32::isMinimized(hwnd);
        if (mini != minimized_) { minimized_ = mini; if (mini) autosave(); }
        if (mini) { sf::sleep(sf::milliseconds(50)); pollSaves(); continue; }

        advance(dt);
        drainOutbox();
        updateFollow();
        panKeys(dt);
        if (painting_ && mouseInside_ && sim_ && (screens_->tool == ui::Tool::Plan || screens_->tool == ui::Tool::Unplan)) {
            const auto w = renderer_.cam.screenToWorld(mouseX_, mouseY_);
            applyTool(w[0], w[1], false);
        }
        renderer_.view.show.plan = screens_->planView();
        buildUi(float(dt), clock_.getElapsedTime().asSeconds());
        window.clear();
        renderer_.frame(window, inputs(clock_.getElapsedTime().asSeconds(), dt));
        window.display();

        frames_++;
        fpsT_ += dt;
        if (fpsT_ >= 1) { fps_ = frames_; tps_ = ticks_; frames_ = ticks_ = 0; fpsT_ = 0; }
        autosaveT_ += dt;
        if (autosaveT_ >= AUTOSAVE_SECONDS) autosave();
        pollSaves();
        if (pending_) {
            auto f = std::move(pending_);
            pending_ = nullptr;
            f();
            frameClock.restart();
        }
    }
    // closing: save the settings (placement was read on Closed) and the colony
    settings_.save();
    autosave(true);
    saver_.waitIdle();
    window_ = nullptr;
    return 0;
}

// ---- --shot ------------------------------------------------------------------------------------------

int Game::shot() {
    if (cl_.load) {
        io::LoadResult r = io::load(io::readFile(utf8Path(*cl_.load)));
        for (const auto& n : r.notes) log::info("import: {}", n);
        start(std::move(r.sim), false);
    } else {
        SimOptions o;
        o.seed = cl_.seed;
        o.biome = cl_.biome;
        o.randState = cl_.randState;
        start(std::make_unique<Sim>(o), cl_.menu);
    }
    if (cl_.menu) showMenu();
    if (cl_.tick) sim_->time.tick = *cl_.tick;
    if (cl_.weather) {
        if (const auto s = weatherFromKey(*cl_.weather)) sim_->weather->force(*s, 1.0);   // a whole day, for screenshots/tests
        else log::info("unknown weather {}", *cl_.weather);
    }
    sim_->plants->render(sim_->time.season());
    renderer_.roleView = RoleView(cl_.roles);
    renderer_.view.show.moisture = cl_.showMoisture;
    renderer_.view.show.pher = cl_.showTrails;
    screens_->planLocked = cl_.showPlan;
    const bool withUi = cl_.hud || cl_.tab || cl_.menu || cl_.select || cl_.tool;
    if (!withUi) screens_->setHidden(true);
    // run; with --until, stop as soon as a visitor of that kind turns up on its own (nothing is spawned)
    const auto untilType = cl_.until ? creatureFromKey(*cl_.until) : std::nullopt;
    const Creature* found = nullptr;
    int ran = 0;
    std::deque<std::pair<int, SimEvent>> recent;   // only the last 600 ticks' events reach the presentation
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
    sf::ContextSettings cs;
    cs.antiAliasingLevel = 4;
    sf::RenderTexture rt;
    if (!rt.resize({unsigned(cl_.shotW), unsigned(cl_.shotH)}, cs)) { log::info("FAIL shot RenderTexture"); return 3; }
    renderer_.uiScale = cl_.scale;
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
    if (cl_.tab) {
        static const char* TABS[] = {"colony", "story", "manage", "upgrades", "world", "game"};
        for (int k = 0; k < 6; k++) if (*cl_.tab == TABS[k]) screens_->togglePanel(ui::Tab(k));
    }
    if (cl_.tool) {
        static const char* TOOLS[] = {"inspect", "plan", "chamber", "unplan"};
        for (int k = 0; k < 4; k++) if (*cl_.tool == TOOLS[k]) screens_->setTool(ui::Tool(k));
    }
    if (cl_.select && sim_->colony)
        for (const auto& a : sim_->colony->ants)
            if (a->alive && a->caste == Caste::Worker) { selection_ = {Selection::Kind::Ant, a->id}; break; }
    renderer_.view.show.plan = screens_->planView() || cl_.showPlan;
    if (cl_.lightning && cl_.benchRender <= 0) {   // (with --bench-render: when the timed frames start)
        sim_->weather->strike(std::clamp(int(renderer_.cam.x), 0, sim_->world->W - 1));
        drainOutbox();
    }
    if (cl_.benchRender > 0) {
        // frame times: one sim tick per frame (1x), UI built and drawn, GPU finished each frame
        std::vector<double> ms;
        double simMs = 0, uiMs = 0;
        RenderProfile prof;
        Sampler sampler;
        for (int f = 0; f < cl_.benchRender + 30; f++) {
            const auto t0 = std::chrono::steady_clock::now();
            if (f == 30 && cl_.lightning) sim_->weather->strike(std::clamp(int(renderer_.cam.x), 0, sim_->world->W - 1));
            sim_->tick();
            drainOutbox();
            const auto t1 = std::chrono::steady_clock::now();
            rt.clear();
            if (withUi) buildUi(1.f / 60, 5.0 + f / 60.0);
            else { ctx_->beginFrame(float(cl_.scale), float(cl_.shotW), float(cl_.shotH), f / 60.0, 1.f / 60); ctx_->endFrame(); }
            const auto tUi = std::chrono::steady_clock::now();
            renderer_.profile = f < 30 ? nullptr : &prof;
            renderer_.frame(rt, inputs(f / 60.0, 1.0 / 60));
            renderer_.profile = nullptr;
            rt.display();
            glFinish();
            const auto t2 = std::chrono::steady_clock::now();
            if (f < 30) continue;   // warm-up (glyph caches, textures)
            if (f == 30 && cl_.sample) sampler.start();
            ms.push_back(std::chrono::duration<double, std::milli>(t2 - t1).count());
            simMs += std::chrono::duration<double, std::milli>(t1 - t0).count();
            uiMs += std::chrono::duration<double, std::milli>(tUi - t1).count();
        }
        if (cl_.sample) { sampler.stop(); for (const auto& l : sampler.report(25, 40)) log::info("sample {}", l); }
        std::sort(ms.begin(), ms.end());
        double sum = 0;
        for (double v : ms) sum += v;
        log::info("bench-render {}x{} ui={} frames {}: render avg {:.2f} ms, median {:.2f}, p95 {:.2f}, max {:.2f} | sim tick avg {:.3f} ms",
                  cl_.shotW, cl_.shotH, withUi, ms.size(), sum / ms.size(), ms[ms.size() / 2], ms[ms.size() * 95 / 100], ms.back(), simMs / ms.size());
        std::string stages = std::format("  ui build {:.2f}", uiMs / ms.size());
        for (int k = 0; k < RenderProfile::N; k++) stages += std::format(" | {} {:.2f}", RenderProfile::name(k), prof.ms[size_t(k)] / std::max(1, prof.frames));
        log::info("bench-render stages (ms/frame):{} || particles {}", stages, renderer_.particleCount());
        // the picture is the last timed frame (the sim ran under it: digging dust, falling leaves ...)
        const bool saved = savePng(rt, utf8Path(*cl_.shot));
        return saved ? 0 : 2;
    }
    // Let falling rain/snow fill the view first (drops spawn at the top and need ~100 frames to land).
    const int warmup = sim_->weather->rain > 0.02 ? 150 : 40;   // (markers fade in over ~35 frames)
    for (int f = 0; f <= warmup; f++) {
        rt.clear();
        if (withUi) {
            buildUi(1.f / 60, 5.0 + f / 60.0);
        } else {
            ctx_->beginFrame(float(cl_.scale), float(cl_.shotW), float(cl_.shotH), f / 60.0, 1.f / 60);
            ctx_->endFrame();
        }
        renderer_.frame(rt, inputs(f / 60.0, 1.0 / 60));
    }
    rt.display();
    const bool ok = savePng(rt, utf8Path(*cl_.shot));
    log::info("shot {} after {} ticks cam {:.1f},{:.1f},{} -> {}", sim_->seed, ran, renderer_.cam.x, renderer_.cam.y, renderer_.cam.zoom, ok ? "ok" : "FAILED");
    return ok ? 0 : 2;
}

} // namespace ant
