#include "ui/Ui.h"

#include <algorithm>
#include <cmath>

#include "gfx/IconArt.h"

namespace ant::ui {

Id makeId(std::string_view s, int64_t n) {
    uint64_t h = 1469598103934665603ull;
    for (char c : s) { h ^= uint8_t(c); h *= 1099511628211ull; }
    h ^= uint64_t(n) * 0x9E3779B97F4A7C15ull;
    h *= 1099511628211ull;
    return h ? h : 1;
}

namespace {

const sf::Color kBlue = theme::hex(0x0075ff), kBlueHover = theme::hex(0x005cc8);
const sf::Color kBoxLine = theme::hex(0x767676), kBoxLineHover = theme::hex(0x4f4f4f);
const sf::Color kPlaceholder = theme::hex(0x757575);
const sf::Color kFocus = theme::hex(0x101010);

std::string utf8(const std::u32string& s) {
    const auto b = sf::String(s).toUtf8();
    return std::string(b.begin(), b.end());
}

} // namespace

// ---- frame ---------------------------------------------------------------------------------------

void Context::beginFrame(float scale, float w, float h, double timeSec, float dt) {
    p.begin(scale);
    viewW = w;
    viewH = h;
    time_ = timeSec;
    dt_ = dt;
    for (auto& l : lists_) l.clear();
    regions_.clear();
    curRegion_ = 0;
    layer(Layer::Hud);
    // topmost region under the mouse, from the regions declared last frame
    hotRegion_ = 0;
    hotLayer_ = Layer::World;
    const Region* best = nullptr;
    if (in.inside)
        for (const Region& r : last_)
            if (r.r.contains(in.mx, in.my) && (!best || r.layer > best->layer || (r.layer == best->layer && r.order > best->order))) best = &r;
    if (best) { hotRegion_ = best->id; hotLayer_ = best->layer; }
    tipCandidate_ = 0;
}

void Context::endFrame() {
    drawPopup();
    drawTooltip();
    // a press that no text field claimed takes the keyboard focus away
    if (in.pressed && focus_ && active_ != focus_) focus_ = 0;
    if (in.released || !in.down) { if (active_ && !in.down) active_ = 0; }
    last_ = regions_;
    in.pressed = in.released = false;
    in.wheel = 0;
    in.chars.clear();
    in.keys.clear();
}

void Context::render(sf::RenderTarget& t, const sf::Texture& icons, Layer from, Layer to) {
    for (size_t k = size_t(from); k <= size_t(to); k++) lists_[k].render(t, icons);
}

bool Context::overUi(float devX, float devY) const {
    const float x = devX / p.scale(), y = devY / p.scale();
    for (const Region& r : last_) if (r.layer != Layer::World && r.r.contains(x, y)) return true;
    return false;
}

void Context::layer(Layer l) {
    layer_ = l;
    p.target(lists_[size_t(l)]);
    curRegion_ = 0;
}

void Context::region(std::string_view name, const Rect& r) {
    const Id id = makeId(name, int64_t(layer_) * 1000003);
    regions_.push_back({id, layer_, int(regions_.size()), r});
    curRegion_ = id;
}

bool Context::overRegion() const { return in.inside && curRegion_ != 0 && hotRegion_ == curRegion_; }

bool Context::hovered(const Rect& r) const {
    if (!in.inside || !r.contains(in.mx, in.my)) return false;
    if (curRegion_ == 0) return hotRegion_ == 0;
    return hotRegion_ == curRegion_;
}

bool Context::clicked(Id id, const Rect& r) {
    const bool hot = hovered(r);
    if (hot && in.pressed && !active_) active_ = id;
    return in.released && active_ == id && hot;
}

bool Context::rowClicked(Id id, const Rect& r, sf::Color hoverBg, float radius) {
    if (hovered(r)) p.roundRect(r, radius, hoverBg);
    return clicked(id, r);
}

void Context::tooltip(Id id, const Rect& r, std::string_view text) {
    if (!hovered(r) || active_) return;
    tipCandidate_ = id;
    if (tipId_ != id) { tipId_ = id; tipSince_ = time_; tipText_ = std::string(text); tipX_ = in.mx; tipY_ = in.my; tipSeen_ = false; }
}

// Native-looking title tooltip (light, below the cursor), after half a second of hovering.
void Context::drawTooltip() {
    if (tipCandidate_ == 0 || tipCandidate_ != tipId_) { if (tipCandidate_ == 0) tipId_ = 0; return; }
    if (time_ - tipSince_ < 0.6 || tipText_.empty()) return;
    layer(Layer::Tooltip);
    const TextStyle st{Face::Sans, 12, theme::hex(0x1b1b1b)};
    RichText rt;
    rt.layout(p, st, tipText_, 380);
    const float w = rt.width + 16, h = rt.height + 10;
    float x = tipX_, y = tipY_ + 21;
    x = std::min(x, viewW - w - 4);
    if (y + h > viewH - 4) y = tipY_ - h - 6;
    const Rect r{std::round(x), std::round(y), std::ceil(w), std::ceil(h)};
    p.shadow(r, 4, 2, 6, theme::rgba(0, 0, 0, 0.18f));
    p.box(r, 4, theme::hex(0xf9f9f9), theme::hex(0xd9d9d9));
    rt.draw(p, r.x + 8, r.y + 5);
}

// ---- buttons -------------------------------------------------------------------------------------

namespace {

struct BtnLook { TextStyle st; float padX, padY, lineH, radius; };
BtnLook look(Btn kind) {
    switch (kind) {
        case Btn::Small: return {{Face::Sans, 12}, 8, 3, 16, 5};
        case Btn::Big: return {{Face::Serif, 16}, 18, 10, 21, 5};
        default: return {{Face::Sans, 13}, 12, 6, 17, 5};
    }
}

} // namespace

float Context::buttonWidth(const Painter& p, std::string_view label, Btn kind, std::string_view icon) {
    const BtnLook L = look(kind);
    float w = p.width(L.st, label);
    if (!icon.empty()) w += p.iconSize(16) + (label.empty() ? 0 : p.width(L.st, " "));
    return std::ceil(w + 2 * L.padX + 2);
}

bool Context::button(Id id, const Rect& r, std::string_view label, Btn kind, bool on, bool disabled, bool primary, std::string_view icon) {
    const BtnLook L = look(kind);
    const bool hot = hovered(r);
    const float a0 = p.alpha;
    if (disabled) p.alpha *= 0.55f;
    sf::Color bg = hot ? theme::btnHover : theme::btnBg, line = theme::btnLine;
    TextStyle st = L.st;
    if (on || primary) {
        bg = primary && hot ? theme::primaryHover : theme::green;
        line = theme::greenDark;
        st.color = theme::cream;
    }
    p.box(r, L.radius, bg, line);
    // content centred
    const float iconSz = icon.empty() ? 0 : p.iconSize(16);
    const float gap = icon.empty() || label.empty() ? 0 : p.width(st, " ");
    const float cw = iconSz + gap + p.width(st, label);
    float x = std::round(r.x + (r.w - cw) / 2);
    const float lh = L.lineH;
    const float y = r.y + (r.h - lh) / 2;
    if (!icon.empty()) { p.icon(icon, x, y + (lh - iconSz) / 2, iconSz, iconIsGlyph(std::string(icon)) ? st.color : sf::Color::White); x += iconSz + gap; }
    p.text(st, x, y, label, lh);
    p.alpha = a0;
    return clicked(id, r);
}

bool Context::speedButton(Id id, const Rect& r, std::string_view label, bool on, std::string_view icon) {
    const TextStyle st{Face::Sans, 12, on ? theme::cream : theme::ink};
    p.box(r, 4, on ? theme::green : theme::btnBg, on ? theme::greenDark : theme::cardLine);
    const float iconSz = icon.empty() ? 0 : p.iconSize(16);
    const float gap = icon.empty() || label.empty() ? 0 : p.width(st, " ");
    const float cw = iconSz + gap + p.width(st, label);
    float x = std::round(r.x + (r.w - cw) / 2);
    const float y = r.y + (r.h - 16) / 2;
    if (!icon.empty()) { p.icon(icon, x, y + (16 - iconSz) / 2, iconSz, iconIsGlyph(std::string(icon)) ? st.color : sf::Color::White); x += iconSz + gap; }
    p.text(st, x, y, label, 16);
    return clicked(id, r);
}

bool Context::chip(Id id, const Rect& r, std::string_view label, bool on) {
    p.box(r, 12, on ? theme::chipOn : theme::chipBg, on ? theme::gold : theme::chipLine);
    const TextStyle st{Face::Sans, 12, theme::darkText};
    p.text(st, std::round(r.x + (r.w - p.width(st, label)) / 2), r.y + (r.h - 16) / 2, label, 16);
    return clicked(id, r);
}

// ---- form controls -------------------------------------------------------------------------------

bool Context::checkbox(Id id, float x, float y, bool& value, std::string_view label, float* outW) {
    const TextStyle st{Face::Sans, 13, theme::ink};
    const float tw = p.width(st, label);
    const Rect row{x, y, 26 + tw, 19};
    if (outW) *outW = row.w;
    const bool hot = hovered(row);
    const Rect box{x + 4, y + 3, 13, 13};
    if (value) {
        p.roundRect(box, 2, hot ? kBlueHover : kBlue);
        p.polyline({{box.x + 2.8f, box.y + 6.6f}, {box.x + 5.3f, box.y + 9.1f}, {box.x + 10.3f, box.y + 3.9f}}, 1.7f, sf::Color::White);
    } else {
        p.box(box, 2, sf::Color::White, hot ? kBoxLineHover : kBoxLine);
    }
    p.text(st, x + 26, y + 1, label, 17);
    if (clicked(id, row)) { value = !value; return true; }
    return false;
}

bool Context::slider(Id id, const Rect& r, double& value, double lo, double hi, double step) {
    // Edge's range input with accent-color: gold fill and thumb, dark track
    const float thumb = 16, trackH = 8;
    const float x0 = r.x + 2 + thumb / 2, x1 = r.r() - 2 - thumb / 2;
    const float cy = std::round(r.y + r.h / 2);
    const bool hot = hovered(r);
    if (hot && in.pressed && !active_) active_ = id;
    bool changed = false;
    if (active_ == id && in.down) {
        double t = std::clamp(double((in.mx - x0) / std::max(1.f, x1 - x0)), 0.0, 1.0);
        double v = lo + t * (hi - lo);
        if (step > 0) v = lo + std::round((v - lo) / step) * step;
        v = std::clamp(v, lo, hi);
        if (v != value) { value = v; changed = true; }
    }
    const float t = float(hi > lo ? (value - lo) / (hi - lo) : 0);
    const float tx = x0 + (x1 - x0) * t;
    const Rect track{r.x + 2, cy - trackH / 2, r.w - 4, trackH};
    p.box(track, trackH / 2, theme::hex(0x3b3b3b), theme::hex(0x858585));
    p.roundRect({track.x, track.y, tx - track.x, trackH}, trackH / 2, theme::gold);
    p.circle(tx, float(cy), thumb / 2, active_ == id || hot ? theme::hex(0xd8b55a) : theme::gold);
    return changed;
}

bool Context::textField(Id id, const Rect& r, std::string& value, std::string_view placeholder, size_t maxLen) {
    const TextStyle st{Face::Arial, 13, theme::ink};
    const bool hot = hovered(r);
    if (hot && in.pressed) { focus_ = id; active_ = id; caret_ = utf32(value).size(); caretT_ = time_; }
    bool changed = false;
    if (focus_ == id) {
        std::u32string s = utf32(value);
        caret_ = std::min(caret_, s.size());
        for (char32_t c : in.chars) {
            if (c < 32 || c == 127) continue;
            if (s.size() >= maxLen) break;
            s.insert(s.begin() + ptrdiff_t(caret_++), c);
            changed = true;
        }
        using K = sf::Keyboard::Key;
        for (const KeyPress& k : in.keys) {
            if (k.code == K::Backspace && caret_ > 0) { s.erase(s.begin() + ptrdiff_t(--caret_)); changed = true; }
            else if (k.code == K::Delete && caret_ < s.size()) { s.erase(s.begin() + ptrdiff_t(caret_)); changed = true; }
            else if (k.code == K::Left && caret_ > 0) caret_--;
            else if (k.code == K::Right && caret_ < s.size()) caret_++;
            else if (k.code == K::Home) caret_ = 0;
            else if (k.code == K::End) caret_ = s.size();
            else if (k.code == K::Enter || k.code == K::Escape) focus_ = 0;
            else if (k.ctrl && k.code == K::V) {
                for (char32_t c : sf::Clipboard::getString().toUtf32()) {
                    if (c < 32 || s.size() >= maxLen) continue;
                    s.insert(s.begin() + ptrdiff_t(caret_++), c);
                    changed = true;
                }
            } else if (k.ctrl && k.code == K::A) caret_ = s.size();
            caretT_ = time_;
        }
        if (changed) value = utf8(s);
    }
    p.box(r, 5, theme::inputBg, theme::btnLine);
    if (focus_ == id) p.roundRectLine(r.inset(-1), 6, 2, kFocus);
    const float ty = r.y + (r.h - 15) / 2;
    p.pushClip(r.inset(1));
    if (value.empty()) p.text({Face::Arial, 13, kPlaceholder}, r.x + 8, ty, placeholder, 15);
    else p.text(st, r.x + 8, ty, value, 15);
    if (focus_ == id && std::fmod(time_ - caretT_, 1.0) < 0.5) {
        const auto s = utf32(value);
        const float cx = r.x + 8 + p.width(st, utf8(s.substr(0, caret_)));
        p.rect({std::round(cx), ty, 1, 15}, theme::ink);
    }
    p.popClip();
    return changed;
}

bool Context::select(Id id, const Rect& r, int& index, const std::vector<std::string>& options, const std::vector<std::string>& icons) {
    const TextStyle st{Face::Arial, 13, theme::ink};
    p.box(r, 5, theme::inputBg, theme::btnLine);
    if (popup_.id == id) p.roundRectLine(r.inset(-1), 6, 2, kFocus);
    float x = r.x + 8;
    const float lh = 15, ty = r.y + (r.h - lh) / 2;
    if (index >= 0 && index < int(options.size())) {
        if (size_t(index) < icons.size() && !icons[size_t(index)].empty()) {
            p.icon(icons[size_t(index)], x, r.y + (r.h - 16) / 2, 16);
            x += 16 + p.width(st, " ");
        }
        p.text(st, x, ty, p.fit(st, options[size_t(index)], r.r() - 28 - x), lh);
    }
    // chevron
    const float cx = r.r() - 15, cy = r.y + r.h / 2;
    p.polyline({{cx - 4.5f, cy - 2.2f}, {cx, cy + 2.3f}, {cx + 4.5f, cy - 2.2f}}, 1.2f, theme::hex(0x3a3a3a));
    if (clicked(id, r)) {
        if (popup_.id == id) popup_ = {};
        else { popup_ = {}; popup_.id = id; popup_.anchor = r; popup_.index = &index; popup_.options = options; popup_.icons = icons; }
    }
    return false;
}

// The open select's option list (drawn last, on top of everything).
void Context::drawPopup() {
    if (!popup_.id) return;
    if (!popup_.index) { popup_ = {}; return; }
    layer(Layer::Popup);
    const float itemH = 22;
    const float h = itemH * float(popup_.options.size()) + 6;
    Rect r{popup_.anchor.x, popup_.anchor.b() + 2, popup_.anchor.w, h};
    if (r.b() > viewH - 4) r.y = popup_.anchor.y - h - 2;
    region("popup", r);
    p.shadow(r, 4, 3, 10, theme::rgba(0, 0, 0, 0.25f));
    p.box(r, 4, sf::Color::White, theme::hex(0xb9b9b9));
    const TextStyle st{Face::Arial, 13, theme::hex(0x1b1b1b)};
    bool picked = false;
    for (size_t k = 0; k < popup_.options.size(); k++) {
        const Rect it{r.x + 3, r.y + 3 + itemH * float(k), r.w - 6, itemH};
        const bool hot = hovered(it);
        if (hot || int(k) == *popup_.index) p.roundRect(it, 3, hot ? theme::hex(0xd1e8ff) : theme::hex(0xededed));
        float x = it.x + 6;
        if (k < popup_.icons.size() && !popup_.icons[k].empty()) { p.icon(popup_.icons[k], x, it.y + 3, 16); x += 16 + p.width(st, " "); }
        p.text(st, x, it.y + (itemH - 15) / 2, p.fit(st, popup_.options[k], it.r() - x - 4), 15);
        if (clicked(makeId("popup-item", int64_t(k)), it)) { *popup_.index = int(k); picked = true; }
    }
    // a click anywhere else closes the list
    if (picked || (in.pressed && !r.contains(in.mx, in.my) && !popup_.anchor.contains(in.mx, in.my))) popup_ = {};
}

// ---- scrolling -----------------------------------------------------------------------------------

float Context::beginScroll(Id id, const Rect& view) {
    Scroll& s = scrolls_[id];
    s.view = view;
    const float maxY = std::max(0.f, s.contentH - view.h);
    if (hovered(view) && in.wheel != 0) s.y -= in.wheel * 100;
    // dragging the thumb
    if (s.contentH > view.h) {
        const float th = std::max(30.f, view.h * view.h / s.contentH);
        const float ty = view.y + (view.h - th) * (maxY > 0 ? s.y / maxY : 0);
        const Rect thumb{view.r() - 10, ty, 10, th};
        const Id tid = id ^ 0x5555;
        if (hovered(thumb) && in.pressed && !active_) { active_ = tid; s.grabY = in.my; s.grabScroll = s.y; }
        if (active_ == tid && in.down && view.h > th) s.y = s.grabScroll + (in.my - s.grabY) * maxY / (view.h - th);
    }
    s.y = std::clamp(s.y, 0.f, maxY);
    scrollStack_.push_back(id);
    p.pushClip(view);
    return s.y;
}

void Context::endScroll(Id id, float contentH) {
    p.popClip();
    if (!scrollStack_.empty()) scrollStack_.pop_back();
    Scroll& s = scrolls_[id];
    s.contentH = contentH;
    const Rect& v = s.view;
    if (contentH > v.h + 0.5f) {
        const float maxY = contentH - v.h;
        const float th = std::max(30.f, v.h * v.h / contentH);
        const float ty = v.y + (v.h - th) * std::min(1.f, s.y / maxY);
        const bool hot = hovered({v.r() - 12, v.y, 12, v.h});
        const float w = hot || active_ == (id ^ 0x5555) ? 8.f : 4.f;
        p.roundRect({v.r() - w - 2, ty + 2, w, th - 4}, w / 2, theme::rgba(0, 0, 0, hot ? 0.38f : 0.25f));
    }
}

} // namespace ant::ui
