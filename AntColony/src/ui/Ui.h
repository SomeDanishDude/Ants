#pragma once
// Immediate-mode UI: every frame the screens are rebuilt from the game state; widgets draw
// themselves and report clicks. Hit-testing uses the regions (cards, toolbar, panel, menu) declared
// in the previous frame, so a higher layer always shields the ones below it and the world.
// All coordinates are CSS pixels (device pixels / DPI scale), like the web version's stylesheet.
#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "ui/Paint.h"

namespace ant::ui {

enum class Layer : uint8_t { World, Hud, Panel, Banner, Menu, Popup, Tooltip, Count };

using Id = uint64_t;
Id makeId(std::string_view s, int64_t n = 0);

struct KeyPress { sf::Keyboard::Key code; bool ctrl = false, shift = false; };

struct Input {
    float mx = -1e6f, my = -1e6f;       // mouse, CSS px
    bool inside = false;                // mouse inside the window
    bool down = false;                  // left button held
    bool pressed = false, released = false;
    float wheel = 0;                    // notches this frame (+ = up)
    std::u32string chars;               // typed characters
    std::vector<KeyPress> keys;
};

enum class Btn : uint8_t { Normal, Small, Big };

class Context {
public:
    explicit Context(Painter& p) : p(p) {}

    // ---- frame ----
    void beginFrame(float scale, float viewW, float viewH, double timeSec, float dt);
    void endFrame();
    void render(sf::RenderTarget& t, const sf::Texture& icons, Layer from, Layer to);   // draws layers [from, to]
    // ---- input routing (called from the event loop with device coordinates) ----
    bool overUi(float devX, float devY) const;          // a UI region from the last frame covers this point
    bool capturing() const { return active_ != 0; }     // a widget holds the mouse (slider drag, pressed button)
    bool typing() const { return focus_ != 0; }         // a text field has the keyboard
    void clearFocus() { focus_ = 0; }

    // ---- structure ----
    void layer(Layer l);
    Layer currentLayer() const { return layer_; }
    void region(std::string_view name, const Rect& r);  // declares a mouse-blocking area (needed for hover)
    bool hovered(const Rect& r) const;                  // mouse over r and r's region is on top
    bool overRegion() const;                            // mouse over the current region
    bool clicked(Id id, const Rect& r);                 // generic press+release inside r
    bool rowClicked(Id id, const Rect& r, sf::Color hoverBg, float radius = 4);   // highlight on hover
    void tooltip(Id id, const Rect& r, std::string_view text);   // native-style title tooltip after a delay
    float time() const { return float(time_); }

    // ---- widgets (look of the web version's CSS classes) ----
    bool button(Id id, const Rect& r, std::string_view label, Btn kind = Btn::Normal, bool on = false, bool disabled = false,
                bool primary = false, std::string_view icon = {});
    static float buttonWidth(const Painter& p, std::string_view label, Btn kind, std::string_view icon = {});
    static float buttonHeight(Btn kind) { return kind == Btn::Small ? 24.f : kind == Btn::Big ? 43.f : 31.f; }
    bool speedButton(Id id, const Rect& r, std::string_view label, bool on, std::string_view icon = {});   // .spd
    bool chip(Id id, const Rect& r, std::string_view label, bool on);                                     // .chip
    bool checkbox(Id id, float x, float y, bool& value, std::string_view label, float* outW = nullptr);   // label.check
    bool slider(Id id, const Rect& r, double& value, double lo, double hi, double step);                  // input[type=range]
    bool textField(Id id, const Rect& r, std::string& value, std::string_view placeholder, size_t maxLen);
    bool select(Id id, const Rect& r, int& index, const std::vector<std::string>& options, const std::vector<std::string>& icons = {});
    // Scroll area: content is drawn at y - scrollY inside a clip; call end with the content height.
    float beginScroll(Id id, const Rect& viewport);
    void endScroll(Id id, float contentHeight);

    Painter& p;
    Input in;
    float viewW = 0, viewH = 0;

private:
    struct Region { Id id; Layer layer; int order; Rect r; };
    struct Scroll { float y = 0, contentH = 0; Rect view; bool dragging = false; float grabY = 0, grabScroll = 0; };
    struct Popup { Id id = 0; Rect anchor; int* index = nullptr; std::vector<std::string> options, icons; int hover = -1; };

    void drawTooltip();
    void drawPopup();

    std::array<DrawList, size_t(Layer::Count)> lists_;
    Layer layer_ = Layer::Hud;
    std::vector<Region> regions_, last_;
    Id curRegion_ = 0;
    Id hotRegion_ = 0;              // topmost region under the mouse (last frame)
    Layer hotLayer_ = Layer::World;
    Id active_ = 0, focus_ = 0;
    Id tipId_ = 0, tipCandidate_ = 0;
    double tipSince_ = 0;
    std::string tipText_;
    float tipX_ = 0, tipY_ = 0;
    bool tipSeen_ = false;
    double time_ = 0;
    float dt_ = 0;
    std::unordered_map<Id, Scroll> scrolls_;
    std::vector<Id> scrollStack_;
    Popup popup_;
    size_t caret_ = 0;
    double caretT_ = 0;
};

} // namespace ant::ui
