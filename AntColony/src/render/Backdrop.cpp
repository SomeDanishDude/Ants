#include "render/Backdrop.h"

#include <algorithm>
#include <cmath>

#include "core/JsMath.h"
#include "sim/Data.h"
#include "sim/World.h"

namespace ant {

void Backdrop::update(const World& world, const Biome& biome, int season, const std::array<int, 3>& skyBot, double light) {
    const std::string key = std::to_string(season) + "|" + std::to_string(int(js::round(light * 40))) + "|" +
                            std::to_string(skyBot[0] >> 3) + "," + std::to_string(skyBot[1] >> 3) + "," + std::to_string(skyBot[2] >> 3);
    if (key == key_) return;
    key_ = key;

    const int W = world.W;
    const double base = world.surfBase;
    const BiomeBackdrop& bd = biome.backdrop;
    const bool snowy = biome.climate.snow;
    const Rgb night = {14, 18, 44};
    const Rgb sky = {double(skyBot[0]), double(skyBot[1]), double(skyBot[2])};
    // reach well below the lowest valley so the sky can never peek through under the backdrop
    double low = base;
    for (int x = 0; x < W; x += 4) low = std::max(low, double(world.surf[size_t(x)]));
    const unsigned ch = js::toUint32(low + 24);
    const unsigned aa = std::min(4u, sf::RenderTexture::getMaximumAntiAliasingLevel());

    for (int L = 0; L < 2; L++) {
        const BackdropLayer& layer = shapes_[size_t(L)];
        sf::RenderTexture& rt = rt_[size_t(L)];
        if (rt.getSize() != sf::Vector2u(unsigned(W), ch)) {
            sf::ContextSettings cs;
            cs.antiAliasingLevel = aa;
            ok_[size_t(L)] = rt.resize({unsigned(W), ch}, cs);
            rt.setSmooth(true);
        }
        if (!ok_[size_t(L)]) continue;

        Rgb col = hexRgb(L == 0 ? bd.farColor : bd.nearColor);
        if (season == 2) col = mixRgb(col, {190, 130, 70}, 0.38);
        if (season == 3 && snowy) col = mixRgb(col, {150, 150, 140}, 0.45);
        if (season == 0) col = mixRgb(col, {140, 190, 110}, 0.12);
        const double haze = L == 0 ? 0.5 : 0.22;
        col = mixRgb(col, sky, haze);
        auto lit = [&](const Rgb& c3) { return mixRgb(shadeRgb(c3, 0.35 + 0.65 * light), night, (1 - light) * 0.35); };
        const sf::Color dark = draw::css(lit(shadeRgb(col, 0.86)));
        const sf::Color mid = draw::css(lit(col));
        const sf::Color hi = draw::css(lit(shadeRgb(col, 1.1)));
        const sf::Color trunk = draw::css(lit(mixRgb(hexRgb(bd.trunk), sky, haze)));

        batch_.clear();
        const float b = float(base);
        for (const BackdropItem& it : layer.items) {
            const float x = float(it.x), h = float(it.h), r = float(it.r);
            const float top = b - h;
            if (it.kind == "pine") {
                batch_.rect(x - 1, top + h * 0.6f, 2, h * 0.4f, trunk);
                batch_.tri({x, top}, {x - r * 0.8f, b - h * 0.15f}, {x + r * 0.8f, b - h * 0.15f}, dark);
                batch_.tri({x, top}, {x - r * 0.5f, b - h * 0.35f}, {x, b - h * 0.35f}, mid);
                continue;
            }
            if (it.kind == "palm") {
                batch_.quadCurve({x, b}, {x + 6, top + h * 0.5f}, {x + 3, top}, 2, trunk);
                for (int f = 0; f < 6; f++)
                    batch_.ellipse(x + 3 + std::cos(float(f)) * r * 0.6f, top + std::sin(float(f) * 2) * 2, r * 0.7f, 2.5f, f * 0.5f, mid);
                continue;
            }
            if (it.kind == "shrub") {
                batch_.ellipse(x, b - 2, r * 0.9f, r * 0.5f, 0, dark);
                continue;
            }
            if (!(season == 3 && snowy)) {
                batch_.rect(x - 1.5f, top + r, 3, h - r, trunk);
                for (int p = 0; p < it.puffs; p++) {
                    const float ox = (p - (it.puffs - 1) / 2.f) * r * 0.9f, oy = (p % 2) * r * 0.35f;
                    batch_.circle(x + ox, top + r + oy, r, dark);
                    batch_.circle(x + ox - r * 0.15f, top + r + oy - r * 0.15f, r * 0.82f, mid);
                    batch_.circle(x + ox - r * 0.4f, top + r + oy - r * 0.4f, r * 0.35f, hi);
                }
            } else {
                // bare winter trees
                batch_.line(x, b, x, top + r * 0.5f, 1.5f, trunk);
                for (int k = 0; k < 4; k++) {
                    const float by = top + r * (0.6f + k * 0.35f), dx = (k % 2 ? 1.f : -1.f) * r * 0.8f;
                    batch_.line(x, by + r * 0.4f, x + dx, by - r * 0.2f, 1, trunk);
                }
            }
        }
        // ground hills in front: trapezoids from each hill segment down to the bottom edge
        const sf::Color hill = L == 0 ? dark : mid;
        const float off = L == 0 ? 6.f : 10.f, bottom = float(ch);
        sf::Vector2f prev{0, bottom};
        for (const auto& hp : layer.hills) {
            const sf::Vector2f cur{float(hp[0]), float(hp[1]) + off};
            batch_.quad(prev, cur, {cur.x, bottom}, {prev.x, bottom}, hill);
            prev = cur;
        }
        batch_.quad(prev, {float(W), bottom}, {float(W), bottom}, {prev.x, bottom}, hill);

        rt.clear(sf::Color::Transparent);
        batch_.draw(rt);
        rt.display();
    }
}

void Backdrop::draw(sf::RenderTarget& t, const Camera& cam, double worldW, sf::Color tint) const {
    const double z = cam.zoom, top = cam.top();
    // The layer textures hold premultiplied colour after multisample resolve.
    sf::RenderStates st;
    st.blendMode = sf::BlendMode(sf::BlendMode::Factor::One, sf::BlendMode::Factor::OneMinusSrcAlpha);
    for (int L = 0; L < 2; L++) {
        if (!ok_[size_t(L)]) continue;
        const double p = shapes_[size_t(L)].p;
        // Parallax around the view's centre. (The web version anchored it to the view's left edge,
        // which slid the layer past its right end when zoomed out to the whole world width.)
        const double viewW = cam.screenW / z;
        const double lx0 = worldW / 2 + (cam.x - worldW / 2) * p - viewW / 2;
        sf::Sprite s(rt_[size_t(L)].getTexture());
        s.setPosition({float((0 - lx0) * z), float((0 - top) * z)});
        s.setScale({float(z), float(z)});
        s.setColor(tint);   // (premultiplied colour stays valid: the tint only scales the channels down)
        t.draw(s, st);
    }
}

} // namespace ant
