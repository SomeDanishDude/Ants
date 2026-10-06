#include "render/Overlays.h"

#include <algorithm>
#include <cmath>

#include "core/JsMath.h"
#include "render/WorldView.h"
#include "sim/Colony.h"
#include "sim/Creatures.h"
#include "ui/Fonts.h"

namespace ant {

void Overlays::draw(sf::RenderTarget& t, const Camera& cam, const WorldView& view, const Colony* col, const Creatures* cr, double now,
                    double dpr, const ui::Fonts* fonts) {
    batch_.clear();
    const double z = cam.zoom, left = cam.left(), top = cam.top();
    auto sx = [&](double wx) { return (wx - left) * z; };
    auto sy = [&](double wy) { return (wy - top) * z; };
    const Ant* q = col ? col->queen : nullptr;
    if (q && q->alive && view.inView(q->x, q->y, 20)) {
        const double x = sx(q->x + 0.5), y = sy(q->y + 0.5);
        // soft royal glow
        const double gr = std::max(26 * dpr, z * 7) * (1 + std::sin(now * 2) * 0.08);
        batch_.radial(float(x), float(y), 0.f, float(gr), draw::rgba8(255, 214, 110, 0.32), draw::rgba8(255, 214, 110, 0));
        crown(x, y, z, now, dpr, 1.0);
    }
    // creature tags: names and health bars
    struct Tag { double x, y; std::string name; bool threat; };
    std::vector<Tag> tags;
    if (cr) {
        for (const Creature& c : cr->list) {
            if (!c.alive || c.type == CreatureType::Bird || !view.inView(c.x, c.y, 10)) continue;
            const bool hurt = c.hp < c.maxHp - 0.01;
            if (c.type == CreatureType::Raider && !hurt) continue;
            const double x = sx(c.x + 0.5), y = sy(c.y) - std::max(14 * dpr, z * (c.type == CreatureType::Mole ? 7 : 5));
            if (c.type != CreatureType::Raider) tags.push_back({x, y - 5 * dpr, creatureDef(c.type).name, c.threat});
            if (hurt || c.threat) {
                const double bw = (c.type == CreatureType::Raider ? 14 : 34) * dpr, bh = 4 * dpr, f = std::max(0.0, c.hp / c.maxHp);
                batch_.rect(float(x - bw / 2 - 1), float(y - 1), float(bw + 2), float(bh + 2), draw::rgba8(0, 0, 0, 0.6));
                const sf::Color fill = f > 0.5 ? draw::hex("#7fcf5e") : f > 0.25 ? draw::hex("#e8b84a") : draw::hex("#e05a4a");
                batch_.rect(float(x - bw / 2), float(y), float(bw * f), float(bh), fill);
            }
        }
    }
    batch_.draw(t);
    if (fonts) {
        const unsigned fs = unsigned(js::round(11 * dpr));
        for (const Tag& tag : tags) {
            sf::Text text(fonts->serif(), tag.name, fs);
            const sf::FloatRect b = text.getLocalBounds();
            // centred, with the baseline at tag.y (canvas fillText); SFML puts the baseline at characterSize
            const float px = float(js::round(tag.x - b.size.x / 2 - b.position.x)), py = float(js::round(tag.y - fs));
            text.setFillColor(sf::Color(0, 0, 0, 140));
            text.setPosition({px + 1, py + 1});
            t.draw(text);
            text.setFillColor(tag.threat ? draw::hex("#ffd2c8") : draw::hex("#f3ead8"));
            text.setPosition({px, py});
            t.draw(text);
        }
    }
}

// The queen's pixel crown, bobbing above her (x, y: her centre on screen); `shine` scales its colours.
void Overlays::crown(double x, double y, double z, double now, double dpr, double shine) {
    const double p = std::max(2 * dpr, js::round(z * 0.55));
    const double cy = y - std::max(16 * dpr, z * 5) + std::sin(now * 3) * p * 0.6;
    static const char* CROWN[5] = {"#..#..#", "##.#.##", "#######", "#r#b#r#", "#######"};
    const double cx0 = x - 3.5 * p;
    for (int r = 0; r < 5; r++) {
        for (int c = 0; c < 7; c++) {
            const char ch = CROWN[r][c];
            if (ch == '.') continue;
            sf::Color col = ch == 'r' ? draw::hex("#d6403a") : ch == 'b' ? draw::hex("#4f8fe0")
                            : (r == 0 || c == 0) ? draw::hex("#ffe28a") : r == 4 ? draw::hex("#b8860f") : draw::hex("#f2c23c");
            if (shine != 1.0) col = sf::Color(uint8_t(js::round(col.r * shine)), uint8_t(js::round(col.g * shine)), uint8_t(js::round(col.b * shine)));
            batch_.rect(float(js::round(cx0 + c * p)), float(js::round(cy + r * p)), float(p), float(p), col);
        }
    }
}

void Overlays::drawEmissive(sf::RenderTarget& t, const Camera& cam, const WorldView& view, const Colony* col, double now, double dpr) {
    const Ant* q = col ? col->queen : nullptr;
    if (!q || !q->alive || !view.inView(q->x, q->y, 20)) return;
    batch_.clear();
    const double z = cam.zoom;
    crown((q->x + 0.5 - cam.left()) * z, (q->y + 0.5 - cam.top()) * z, z, now, dpr, 0.8);
    batch_.draw(t);
}

} // namespace ant
