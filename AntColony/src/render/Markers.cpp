#include "render/Markers.h"

#include <algorithm>
#include <cmath>
#include <optional>

#include "core/JsMath.h"
#include "render/IconAtlas.h"
#include "ui/Fonts.h"

namespace ant {

void Markers::add(const ChronicleEntry& e, const std::string& label) {
    if (!e.x || !e.y) return;
    Marker m;
    m.x = *e.x; m.y = *e.y; m.icon = e.icon; m.label = label; m.kind = e.kind;
    list_.push_back(std::move(m));
}

void Markers::draw(sf::RenderTarget& t, const Camera& cam, const IconAtlas& icons, const ui::Fonts* fonts, double dpr) {
    if (list_.empty()) return;
    const double z = cam.zoom, left = cam.left(), top = cam.top();
    const double cw = t.getSize().x, ch = t.getSize().y;
    const unsigned fs = unsigned(js::round(13 * dpr));
    const float iconS = float(ICON_SIZE * std::max(1.0, js::round(dpr)));
    struct Placed { double x, y, w; };
    std::vector<Placed> placed;   // pill rects already drawn this frame, so neighbours stack instead of overlapping
    std::vector<Marker> keep;
    draw::Batch shapes;
    for (Marker& m : list_) {
        m.t -= 1;
        if (m.t <= 0) continue;
        keep.push_back(m);
        const double age = 1 - double(m.t) / m.T;
        const double a = age < 0.08 ? age / 0.08 : m.t < m.T * 0.3 ? m.t / (m.T * 0.3) : 1;
        const double x = (m.x + 0.5 - left) * z, y0 = (m.y - top) * z;
        if (x < -100 || x > cw + 100 || y0 < -100 || y0 > ch + 100) continue;
        double y = y0 - 26 * dpr - std::min(1.0, age * 4) * 8 * dpr;
        // measure: icon + " label"
        std::optional<sf::Text> text;
        double tw = iconS;
        if (fonts && !m.label.empty()) {
            text.emplace(fonts->sans(), sf::String::fromUtf8(m.label.begin(), m.label.end()), fs);
            tw += 4 * dpr + text->getLocalBounds().size.x;
        }
        const double pw = tw + 14 * dpr, ph = 20 * dpr;
        for (int guard = 0; guard < 8; guard++) {
            const auto hit = std::find_if(placed.begin(), placed.end(), [&](const Placed& p) {
                return std::fabs(p.x - x) < (p.w + pw) / 2 + 2 && std::fabs(p.y - y) < ph + 2;
            });
            if (hit == placed.end()) break;
            y = hit->y - ph - 3 * dpr;
        }
        placed.push_back({x, y, pw});
        auto alpha = [&](sf::Color c) { c.a = uint8_t(js::round(c.a * a)); return c; };
        shapes.clear();
        // pin
        shapes.line(float(x), float(y + 10 * dpr), float(x), float(y0 - 3), float(std::max(1.0, dpr)), alpha(draw::rgba8(255, 245, 220, 0.7)));
        const sf::Color dot = m.kind == StoryKind::Bad ? draw::hex("#e0705f") : m.kind == StoryKind::Good ? draw::hex("#8fcf6e") : draw::hex("#e9dcc0");
        shapes.circle(float(x), float(y0 - 2), float(2.5 * dpr), alpha(dot));
        // pill
        const sf::Color pill = m.kind == StoryKind::Bad ? draw::rgba8(90, 30, 24, 0.85) : m.kind == StoryKind::Good ? draw::rgba8(28, 70, 40, 0.85)
                                                                                                                       : draw::rgba8(22, 19, 15, 0.8);
        shapes.roundRect(float(x - pw / 2), float(y - ph / 2), float(pw), float(ph), float(9 * dpr), alpha(pill));
        shapes.draw(t);
        // icon + label
        sf::VertexArray iv(sf::PrimitiveType::Triangles);
        const double ix = x - tw / 2, iy = y - iconS / 2;
        icons.add(iv, m.icon, float(js::round(ix)), float(js::round(iy)), iconS, alpha(sf::Color::White));
        sf::RenderStates st;
        st.texture = &icons.texture();
        t.draw(iv, st);
        if (text) {
            const sf::FloatRect b = text->getLocalBounds();
            text->setFillColor(alpha(draw::hex("#f6efe2")));
            text->setPosition({float(js::round(ix + iconS + 4 * dpr - b.position.x)), float(js::round(y + 1 - b.position.y - b.size.y / 2))});
            t.draw(*text);
        }
    }
    list_ = keep.size() > 60 ? std::vector<Marker>(keep.end() - 60, keep.end()) : std::move(keep);
}

} // namespace ant
