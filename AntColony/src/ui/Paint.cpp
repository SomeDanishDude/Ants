#include "ui/Paint.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "render/IconAtlas.h"

namespace ant::ui {

std::u32string utf32(std::string_view s) {
    const sf::String str = sf::String::fromUtf8(s.begin(), s.end());
    return std::u32string(str.toUtf32());
}

// ---- DrawList ------------------------------------------------------------------------------------

void DrawList::clear() {
    cmds_.clear();
    texts_.clear();
    vertTex_.clear();
    clips_.clear();
    clipStack_.clear();
    usedBatches_ = 0;
    usedVerts_ = 0;
}

draw::Batch& DrawList::shapes() {
    if (!cmds_.empty() && cmds_.back().kind == K::Shapes) return batches_[cmds_.back().index];
    if (usedBatches_ == batches_.size()) batches_.emplace_back();
    batches_[usedBatches_].clear();
    cmds_.push_back({K::Shapes, usedBatches_});
    return batches_[usedBatches_++];
}

void DrawList::text(const sf::Text* t, sf::Vector2f pos) {
    texts_.push_back({t, pos});
    cmds_.push_back({K::Text, texts_.size() - 1});
}

sf::VertexArray& DrawList::textured(const sf::Texture* tex) {
    const K kind = tex ? K::Textured : K::Icons;
    if (!cmds_.empty() && cmds_.back().kind == kind && vertTex_[cmds_.back().index] == tex) return verts_[cmds_.back().index];
    if (usedVerts_ == verts_.size()) verts_.emplace_back(sf::PrimitiveType::Triangles);
    verts_[usedVerts_].clear();
    if (vertTex_.size() <= usedVerts_) vertTex_.resize(usedVerts_ + 1);
    vertTex_[usedVerts_] = tex;
    cmds_.push_back({kind, usedVerts_});
    return verts_[usedVerts_++];
}

sf::VertexArray& DrawList::icons() { return textured(nullptr); }

void DrawList::pushClip(const sf::FloatRect& r) {
    clips_.push_back(r);
    cmds_.push_back({K::Clip, clips_.size() - 1});
}

void DrawList::popClip() { cmds_.push_back({K::Unclip, 0}); }

void DrawList::render(sf::RenderTarget& t, const sf::Texture& iconTexture) const {
    const sf::Vector2f T(t.getSize());
    std::vector<size_t> stack;
    auto apply = [&]() {
        if (stack.empty()) { t.setView(sf::View(sf::FloatRect({0.f, 0.f}, T))); return; }
        sf::FloatRect r = clips_[stack.back()];
        // clip to the target
        const float x0 = std::max(0.f, r.position.x), y0 = std::max(0.f, r.position.y);
        const float x1 = std::min(T.x, r.position.x + r.size.x), y1 = std::min(T.y, r.position.y + r.size.y);
        r = sf::FloatRect({x0, y0}, {std::max(1.f, x1 - x0), std::max(1.f, y1 - y0)});
        sf::View v(r);
        v.setViewport(sf::FloatRect({r.position.x / T.x, r.position.y / T.y}, {r.size.x / T.x, r.size.y / T.y}));
        t.setView(v);
    };
    for (const Cmd& c : cmds_) {
        switch (c.kind) {
            case K::Shapes: batches_[c.index].draw(t); break;
            case K::Text: {
                sf::RenderStates st;
                st.transform.translate(texts_[c.index].second);
                t.draw(*texts_[c.index].first, st);
                break;
            }
            case K::Icons: {
                sf::RenderStates st;
                st.texture = &iconTexture;
                t.draw(verts_[c.index], st);
                break;
            }
            case K::Textured: {
                sf::RenderStates st;
                st.texture = vertTex_[c.index];
                t.draw(verts_[c.index], st);
                break;
            }
            case K::Clip: stack.push_back(c.index); apply(); break;
            case K::Unclip: if (!stack.empty()) stack.pop_back(); apply(); break;
        }
    }
    if (!stack.empty()) t.setView(sf::View(sf::FloatRect({0.f, 0.f}, T)));
}

// ---- Painter: shapes -----------------------------------------------------------------------------

Painter::Painter(const Fonts& fonts, const IconAtlas& icons) : fonts_(fonts), icons_(icons) {}

namespace {

// Rounded-rectangle outline, clockwise from the top-left arc, n segments per corner.
std::vector<sf::Vector2f> contour(float x, float y, float w, float h, float r, int n) {
    r = std::max(0.f, std::min({r, w / 2, h / 2}));
    const float PI = std::numbers::pi_v<float>;
    const sf::Vector2f c[4] = {{x + r, y + r}, {x + w - r, y + r}, {x + w - r, y + h - r}, {x + r, y + h - r}};
    const float start[4] = {PI, PI * 1.5f, 0, PI * 0.5f};
    std::vector<sf::Vector2f> pts;
    pts.reserve(size_t(4 * (n + 1)));
    for (int k = 0; k < 4; k++)
        for (int s = 0; s <= n; s++) {
            const float a = start[k] + PI * 0.5f * s / n;
            pts.push_back({c[k].x + r * std::cos(a), c[k].y + r * std::sin(a)});
        }
    return pts;
}

int cornerSegments(float rDevice) { return std::clamp(int(rDevice * 0.8f) + 3, 3, 16); }

} // namespace

void Painter::rect(const Rect& r, sf::Color c) {
    if (r.w <= 0 || r.h <= 0) return;
    dl_->shapes().rect(px(r.x), px(r.y), px(r.w), px(r.h), fade(c));
}

void Painter::roundRect(const Rect& r, float radius, sf::Color c) {
    if (r.w <= 0 || r.h <= 0 || c.a == 0) return;
    if (radius <= 0.01f) { rect(r, c); return; }
    const float R = px(radius);
    const auto pts = contour(px(r.x), px(r.y), px(r.w), px(r.h), R, cornerSegments(R));
    const sf::Vector2f mid(px(r.x + r.w / 2), px(r.y + r.h / 2));
    auto& b = dl_->shapes();
    const sf::Color f = fade(c);
    for (size_t k = 0; k < pts.size(); k++) b.tri(mid, pts[k], pts[(k + 1) % pts.size()], f);
}

void Painter::roundRectLine(const Rect& r, float radius, float width, sf::Color c) {
    if (r.w <= 0 || r.h <= 0 || c.a == 0 || width <= 0) return;
    const float W = px(width), R = px(radius);
    const int n = cornerSegments(R);
    const auto o = contour(px(r.x), px(r.y), px(r.w), px(r.h), R, n);
    const auto in = contour(px(r.x) + W, px(r.y) + W, px(r.w) - 2 * W, px(r.h) - 2 * W, std::max(0.f, R - W), n);
    auto& b = dl_->shapes();
    const sf::Color f = fade(c);
    for (size_t k = 0; k < o.size(); k++) {
        const size_t j = (k + 1) % o.size();
        b.quad(o[k], o[j], in[j], in[k], f);
    }
}

void Painter::box(const Rect& r, float radius, sf::Color fill, sf::Color line, float lineW) {
    if (line.a > 0 && lineW > 0) {
        roundRectLine(r, radius, lineW, line);
        roundRect(r.inset(lineW), std::max(0.f, radius - lineW), fill);
    } else {
        roundRect(r, radius, fill);
    }
}

void Painter::polygon(const std::vector<sf::Vector2f>& pts, sf::Color c) {
    if (pts.size() < 3) return;
    auto& b = dl_->shapes();
    const sf::Color f = fade(c);
    const sf::Vector2f p0(px(pts[0].x), px(pts[0].y));
    for (size_t k = 1; k + 1 < pts.size(); k++) b.tri(p0, {px(pts[k].x), px(pts[k].y)}, {px(pts[k + 1].x), px(pts[k + 1].y)}, f);
}

void Painter::line(float x0, float y0, float x1, float y1, float width, sf::Color c) {
    dl_->shapes().line(px(x0), px(y0), px(x1), px(y1), px(width), fade(c));
}

void Painter::polyline(const std::vector<sf::Vector2f>& pts, float width, sf::Color c) {
    std::vector<sf::Vector2f> d;
    d.reserve(pts.size());
    for (auto p : pts) d.push_back({px(p.x), px(p.y)});
    dl_->shapes().polyline(d, px(width), fade(c));
}

void Painter::radialGradient(const Rect& r, sf::Color inner, sf::Color outer) {
    const float cx = px(r.x + r.w / 2), cy = px(r.y + r.h / 2);
    const float rx = px(r.w / 2) * std::numbers::sqrt2_v<float>, ry = px(r.h / 2) * std::numbers::sqrt2_v<float>;
    const sf::Color ci = fade(inner), co = fade(outer);
    auto& b = dl_->shapes();
    const int n = 96;
    for (int k = 0; k < n; k++) {
        const float a0 = 2 * std::numbers::pi_v<float> * k / n, a1 = 2 * std::numbers::pi_v<float> * (k + 1) / n;
        b.tri({cx, cy}, ci, {cx + rx * std::cos(a0), cy + ry * std::sin(a0)}, co, {cx + rx * std::cos(a1), cy + ry * std::sin(a1)}, co);
    }
}

void Painter::circle(float cx, float cy, float r, sf::Color c) { dl_->shapes().circle(px(cx), px(cy), px(r), fade(c)); }

void Painter::ellipseArc(float cx, float cy, float rx, float ry, float a0, float a1, float width, sf::Color c, float dash) {
    const float RX = px(rx), RY = px(ry);
    const int n = std::clamp(int((RX + RY) * std::fabs(a1 - a0) * 0.5f), 12, 400);
    std::vector<sf::Vector2f> pts;
    for (int k = 0; k <= n; k++) {
        const float a = a0 + (a1 - a0) * k / n;
        pts.push_back({px(cx) + RX * std::cos(a), px(cy) + RY * std::sin(a)});
    }
    auto& b = dl_->shapes();
    const sf::Color f = fade(c);
    if (dash <= 0) { b.polyline(pts, px(width), f); return; }
    // dashed: walk the polyline in on/off steps of `dash` device px
    const float D = px(dash);
    float acc = 0;
    bool on = true;
    std::vector<sf::Vector2f> seg{pts[0]};
    for (size_t k = 1; k < pts.size(); k++) {
        sf::Vector2f a = pts[k - 1];
        const sf::Vector2f e = pts[k];
        float len = std::hypot(e.x - a.x, e.y - a.y);
        while (len > 0) {
            const float step = std::min(len, D - acc);
            const sf::Vector2f p = a + (e - a) * (step / len);
            if (on) seg.push_back(p);
            acc += step; len -= step; a = p;
            if (acc >= D - 1e-3f) {
                if (on && seg.size() > 1) b.polyline(seg, px(width), f);
                on = !on; acc = 0;
                seg.assign(1, a);
            }
        }
    }
    if (on && seg.size() > 1) b.polyline(seg, px(width), f);
}

void Painter::ring(float cx, float cy, float r, float width, sf::Color c, float dash) {
    ellipseArc(cx, cy, r, r, 0, 2 * std::numbers::pi_v<float>, width, c, dash);
}

// Gaussian-blurred rounded rectangle (white, alpha = coverage) for 9-slice box shadows.
const sf::Texture& Painter::shadowTexture(int R, int B, int& margin) {
    auto& slot = shadows_[{R, B}];
    if (!slot.first) {
        const double sigma = std::max(0.5, B / 2.0);
        const int M = int(std::ceil(3 * sigma)) + 1;
        const int K = M + R, N = 2 * K + 1;
        sf::Image img({unsigned(N), unsigned(N)}, sf::Color::Transparent);
        const double half = R + 0.5, c = K + 0.5;
        for (int j = 0; j < N; j++)
            for (int i = 0; i < N; i++) {
                const double qx = std::fabs(i + 0.5 - c) - (half - R), qy = std::fabs(j + 0.5 - c) - (half - R);
                const double d = std::hypot(std::max(qx, 0.0), std::max(qy, 0.0)) + std::min(std::max(qx, qy), 0.0) - R;
                const double a = 0.5 * std::erfc(d / (sigma * std::numbers::sqrt2));
                img.setPixel({unsigned(i), unsigned(j)}, sf::Color(255, 255, 255, uint8_t(std::clamp(a, 0.0, 1.0) * 255 + 0.5)));
            }
        slot.first = std::make_unique<sf::Texture>(img);
        slot.first->setSmooth(true);
        slot.second = M;
    }
    margin = slot.second;
    return *slot.first;
}

void Painter::shadow(const Rect& r, float radius, float dy, float blur, sf::Color c) {
    const int R = int(std::lround(px(radius))), B = std::max(1, int(std::lround(px(blur))));
    int M = 0;
    const sf::Texture& tex = shadowTexture(R, B, M);
    const float K = float(M + R);
    const float x0 = std::round(px(r.x)) - M, y0 = std::round(px(r.y + dy)) - M;
    const float x3 = std::round(px(r.r())) + M, y3 = std::round(px(r.b() + dy)) + M;
    if (x3 - x0 < 2 * K || y3 - y0 < 2 * K) return;
    const float x1 = x0 + K, x2 = x3 - K, y1 = y0 + K, y2 = y3 - K;
    const float t0 = 0, t1 = K, tm = K + 0.5f, t2 = K + 1, t3 = 2 * K + 1;
    sf::VertexArray& va = dl_->textured(&tex);
    const sf::Color col = fade(c);
    auto quad = [&](float ax, float ay, float bx, float by, float u0, float v0, float u1, float v1) {
        const sf::Vertex q[6] = {{{ax, ay}, col, {u0, v0}}, {{bx, ay}, col, {u1, v0}}, {{ax, by}, col, {u0, v1}},
                                 {{bx, ay}, col, {u1, v0}}, {{bx, by}, col, {u1, v1}}, {{ax, by}, col, {u0, v1}}};
        for (const auto& v : q) va.append(v);
    };
    quad(x0, y0, x1, y1, t0, t0, t1, t1); quad(x1, y0, x2, y1, tm, t0, tm, t1); quad(x2, y0, x3, y1, t2, t0, t3, t1);
    quad(x0, y1, x1, y2, t0, tm, t1, tm);                                         quad(x2, y1, x3, y2, t2, tm, t3, tm);
    quad(x0, y2, x1, y3, t0, t2, t1, t3); quad(x1, y2, x2, y3, tm, t2, tm, t3); quad(x2, y2, x3, y3, t2, t2, t3, t3);
}

// ---- Painter: text -------------------------------------------------------------------------------

unsigned Painter::pixelSize(const TextStyle& st) const { return unsigned(std::max(1L, std::lround(st.size * s_))); }

float Painter::lineHeight(const TextStyle& st) const {
    const float p = float(pixelSize(st));
    return (std::round(fonts_.ascent(st.face) * p) + std::round(fonts_.descent(st.face) * p)) / s_;
}

float Painter::ascent(const TextStyle& st) const { return std::round(fonts_.ascent(st.face) * float(pixelSize(st))) / s_; }

namespace {

// SFML's letter spacing is a factor of a third of the space width; CSS gives extra pixels.
float spacingFactor(const sf::Font& f, unsigned size, float extraPx) {
    if (extraPx == 0) return 1;
    const float ws = f.getGlyph(U' ', size, false).advance;
    return ws > 0 ? 1 + extraPx * 3 / ws : 1;
}

// Advance width exactly as sf::Text lays it out (device px).
float measure(const sf::Font& f, unsigned size, float extraPx, const std::u32string& s) {
    const float ws = f.getGlyph(U' ', size, false).advance;
    float x = 0;
    char32_t prev = 0;
    for (char32_t c : s) {
        x += f.getKerning(prev, c, size, false);
        prev = c;
        x += (c == U' ' ? ws : f.getGlyph(c, size, false).advance) + extraPx;
    }
    return x;
}

} // namespace

void Painter::begin(float scale) {
    if (scale != s_) { texts_.clear(); widths_.clear(); }
    s_ = scale;
    alpha = 1;
    // drop texts that haven't been drawn for a few seconds (the previous frame's lists are done)
    if (++frame_ % 120 == 0) std::erase_if(texts_, [&](const auto& kv) { return frame_ - kv.second.used > 300; });
    if (widths_.size() > 20000) widths_.clear();
}

namespace {
// face / pixel size / letter spacing as a key prefix
void keyPrefix(std::string& k, Face face, unsigned p, float extra) {
    k.clear();
    k += char(face);
    k += char(p & 255);
    k += char(p >> 8);
    const int ls = int(std::lround(extra * 10));
    k += char(ls & 255);
    k += char((ls >> 8) & 255);
}
} // namespace

const Painter::CachedText& Painter::cached(const TextStyle& st, std::string_view utf8, sf::Color color) {
    const unsigned p = pixelSize(st);
    const float extra = std::round(st.ls * s_ * 10) / 10;
    keyPrefix(key_, st.face, p, extra);
    key_ += char(color.r); key_ += char(color.g); key_ += char(color.b); key_ += char(color.a);
    key_.append(utf8);
    auto it = texts_.find(key_);
    if (it == texts_.end()) {
        const sf::Font& f = fonts_.face(st.face);
        const std::u32string s = utf32(utf8);
        CachedText e;
        e.text = std::make_unique<sf::Text>(f, sf::String(s), p);
        if (extra != 0) e.text->setLetterSpacing(spacingFactor(f, p, extra));
        e.text->setFillColor(color);
        e.width = measure(f, p, extra, s);
        it = texts_.emplace(key_, std::move(e)).first;
    }
    it->second.used = frame_;
    return it->second;
}

float Painter::width(const TextStyle& st, std::string_view utf8) const {
    const unsigned p = pixelSize(st);
    const float extra = std::round(st.ls * s_ * 10) / 10;
    keyPrefix(key_, st.face, p, extra);
    key_.append(utf8);
    auto it = widths_.find(key_);
    if (it == widths_.end()) it = widths_.emplace(key_, measure(fonts_.face(st.face), p, extra, utf32(utf8))).first;
    return it->second / s_;
}

float Painter::text(const TextStyle& st, float x, float yTop, std::string_view utf8, float lineH) {
    if (utf8.empty()) return 0;
    const unsigned p = pixelSize(st);
    const float A = std::round(fonts_.ascent(st.face) * float(p)), D = std::round(fonts_.descent(st.face) * float(p));
    const float L = lineH > 0 ? px(lineH) : A + D;
    const float baseline = std::round(px(yTop) + std::floor((L - (A + D)) / 2) + A);
    const CachedText& e = cached(st, utf8, fade(st.color));
    dl_->text(e.text.get(), {std::round(px(x)), baseline - float(p)});
    return e.width / s_;
}

void Painter::textVertical(const TextStyle& st, float x, float y, std::string_view utf8) {
    const unsigned p = pixelSize(st);
    const float A = std::round(fonts_.ascent(st.face) * float(p));
    // a separate cache entry (marked by the leading tab) carries the rotation
    const std::string k = "\t" + std::string(utf8);
    const CachedText& e = cached(st, k, fade(st.color));
    if (e.text->getRotation() == sf::degrees(0)) {
        e.text->setString(sf::String(utf32(utf8)));
        e.text->setRotation(sf::degrees(-90));
    }
    const float w = width(st, utf8) * s_;
    // local (u, v) -> screen (v + X - vTop, Y + W - u), with the line box top vTop = size - ascent
    dl_->text(e.text.get(), {std::round(px(x) - (float(p) - A)), std::round(px(y) + w)});
}

std::string Painter::fit(const TextStyle& st, std::string_view utf8, float maxW) const {
    if (width(st, utf8) <= maxW) return std::string(utf8);
    std::u32string s = utf32(utf8);
    while (!s.empty()) {
        s.pop_back();
        const auto bytes = sf::String(s + U"…").toUtf8();
        const std::string out(bytes.begin(), bytes.end());
        if (width(st, out) <= maxW) return out;
    }
    return "…";
}

float Painter::iconSize(float css) const {
    const float d = px(css);
    const float k = std::round(d / 16);
    if (k >= 1 && std::fabs(d - 16 * k) <= 0.3f * d) return 16 * k / s_;
    return css;
}

void Painter::icon(std::string_view id, float x, float y, float size, sf::Color tint) {
    const float sz = iconSize(size);
    const float ox = std::round(px(x + (size - sz) / 2)), oy = std::round(px(y + (size - sz) / 2));
    icons_.add(dl_->icons(), std::string(id), ox, oy, px(sz), fade(tint));
}

void Painter::pushClip(const Rect& r) { dl_->pushClip(sf::FloatRect({px(r.x), px(r.y)}, {px(r.w), px(r.h)})); }
void Painter::popClip() { dl_->popClip(); }

// ---- RichText ------------------------------------------------------------------------------------

namespace {

Face boldOf(Face f) { return f == Face::Serif || f == Face::SerifItalic ? Face::SerifBold : Face::SansBold; }
Face italicOf(Face f) { return f == Face::Serif || f == Face::SerifBold ? Face::SerifItalic : Face::SansItalic; }

struct Token { enum Kind { Text, Icon, Break } kind; std::string text; TextStyle st; };

std::vector<Token> parse(const TextStyle& base, std::string_view m) {
    std::vector<Token> out;
    std::vector<TextStyle> stack{base};
    std::string cur;
    auto flush = [&]() { if (!cur.empty()) { out.push_back({Token::Text, cur, stack.back()}); cur.clear(); } };
    size_t i = 0;
    while (i < m.size()) {
        if (m[i] == '<') {
            const size_t e = m.find('>', i);
            if (e != std::string_view::npos) {
                const std::string_view tag = m.substr(i + 1, e - i - 1);
                TextStyle st = stack.back();
                bool known = true;
                if (tag == "b") { flush(); st.face = boldOf(st.face); stack.push_back(st); }
                else if (tag == "i") { flush(); st.face = italicOf(st.face); stack.push_back(st); }
                else if (tag == "bad") { flush(); st.face = boldOf(st.face); st.color = theme::bad; stack.push_back(st); }
                else if (tag == "muted") { flush(); st.color = theme::muted; stack.push_back(st); }
                else if (tag.size() == 8 && tag[0] == 'c' && tag[1] == '#') {
                    flush();
                    st.color = theme::hex(uint32_t(std::stoul(std::string(tag.substr(2)), nullptr, 16)), st.color.a / 255.f);
                    stack.push_back(st);
                }
                else if (tag == "br") { flush(); out.push_back({Token::Break, {}, stack.back()}); }
                else if (!tag.empty() && tag[0] == '/') { flush(); if (stack.size() > 1) stack.pop_back(); }
                else known = false;
                if (known) { i = e + 1; continue; }
            }
        }
        if (m[i] == '{' && m.substr(i, 6) == "{icon:") {
            const size_t e = m.find('}', i);
            if (e != std::string_view::npos) {
                flush();
                out.push_back({Token::Icon, std::string(m.substr(i + 6, e - i - 6)), stack.back()});
                i = e + 1;
                continue;
            }
        }
        if (m[i] == '\n') { flush(); out.push_back({Token::Break, {}, stack.back()}); i++; continue; }
        cur += m[i++];
    }
    flush();
    return out;
}

} // namespace

void RichText::layout(const Painter& p, const TextStyle& base, std::string_view markup, float maxW, float lineH) {
    pieces_.clear();
    base_ = base;
    lineH_ = lineH > 0 ? lineH : p.lineHeight(base);
    iconSize_ = p.iconSize(16);
    const float iconW = iconSize_ + 3;
    width = 0;
    float x = 0;
    int line = 0;
    auto newline = [&]() { width = std::max(width, x); x = 0; line++; };
    for (const Token& t : parse(base, markup)) {
        if (t.kind == Token::Break) { newline(); continue; }
        if (t.kind == Token::Icon) {
            if (maxW > 0 && x > 0 && x + iconSize_ > maxW) newline();
            Piece pc; pc.icon = t.text; pc.x = x; pc.w = iconW; pc.line = line; pc.st = t.st;
            pieces_.push_back(pc);
            x += iconW;
            continue;
        }
        // split into words, each keeping its trailing spaces
        size_t i = 0;
        while (i < t.text.size()) {
            size_t e = t.text.find(' ', i);
            e = e == std::string::npos ? t.text.size() : t.text.find_first_not_of(' ', e);
            if (e == std::string::npos) e = t.text.size();
            std::string word = t.text.substr(i, e - i);
            i = e;
            std::string trimmed = word;
            while (!trimmed.empty() && trimmed.back() == ' ') trimmed.pop_back();
            const float tw = p.width(t.st, trimmed);
            if (maxW > 0 && x > 0 && x + tw > maxW + 0.01f) {
                newline();
                if (trimmed.empty()) continue;   // spaces at a line break vanish
            }
            if (x == 0) { const size_t f = word.find_first_not_of(' '); if (f == std::string::npos) continue; word.erase(0, f); }
            // merge with the previous piece on the same line and style
            if (!pieces_.empty() && pieces_.back().icon.empty() && pieces_.back().line == line && pieces_.back().st.face == t.st.face &&
                pieces_.back().st.color == t.st.color && pieces_.back().st.size == t.st.size) {
                Piece& pc = pieces_.back();
                pc.text += word;
                pc.w = p.width(pc.st, pc.text);
                x = pc.x + pc.w;
            } else {
                Piece pc; pc.st = t.st; pc.text = word; pc.x = x; pc.w = p.width(t.st, word); pc.line = line;
                pieces_.push_back(pc);
                x += pc.w;
            }
        }
    }
    // width of the longest line; trailing spaces don't count
    width = 0;
    for (const Piece& pc : pieces_) {
        float w = pc.w;
        if (!pc.icon.empty()) w = iconSize_;
        else { std::string t = pc.text; while (!t.empty() && t.back() == ' ') t.pop_back(); w = p.width(pc.st, t); }
        width = std::max(width, pc.x + w);
    }
    lines = pieces_.empty() ? 0 : line + 1;
    height = lines * lineH_;
}

void RichText::draw(Painter& p, float x, float y) const {
    for (const Piece& pc : pieces_) {
        const float ly = y + pc.line * lineH_;
        if (!pc.icon.empty()) p.icon(pc.icon, x + pc.x, ly + (lineH_ - iconSize_) / 2, iconSize_);
        else p.text(pc.st, x + pc.x, ly, pc.text, lineH_);
    }
}

} // namespace ant::ui
