#include "render/Sky.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "core/JsMath.h"

namespace ant {

namespace {
struct SkyKey { double h; const char* top; const char* bot; };
const SkyKey SKY[] = {
    {0, "#090e22", "#171e3d"},   {4.4, "#0d1430", "#262a52"},  {5.4, "#2a2d5c", "#b8706a"},
    {6.6, "#5b7db6", "#f2b07a"}, {8.2, "#68a1d7", "#cde4f2"},  {16.6, "#68a1d7", "#d6e8f0"},
    {18.1, "#5e68a6", "#f0a868"}, {19.3, "#3d3a72", "#e07e5e"}, {20.6, "#191d43", "#4a3d6a"},
    {22, "#090e22", "#171e3d"},  {24, "#090e22", "#171e3d"},
};

sf::Color lerpColor(sf::Color a, sf::Color b, double t) {
    auto ch = [t](uint8_t x, uint8_t y) { return uint8_t(js::round(x + (y - x) * t)); };
    return sf::Color(ch(a.r, b.r), ch(a.g, b.g), ch(a.b, b.b), ch(a.a, b.a));
}
} // namespace

SkyColors skyAt(double hour) {
    const size_t n = std::size(SKY);
    for (size_t k = 0; k + 1 < n; k++) {
        const SkyKey& a = SKY[k];
        const SkyKey& b = SKY[k + 1];
        if (hour >= a.h && hour <= b.h) {
            const double span = b.h - a.h;
            const double t = (hour - a.h) / (span != 0 ? span : 1);
            return {mixRgb(hexRgb(a.top), hexRgb(b.top), t), mixRgb(hexRgb(a.bot), hexRgb(b.bot), t)};
        }
    }
    return {hexRgb(SKY[0].top), hexRgb(SKY[0].bot)};
}

void Sky::drawGradient(sf::RenderTarget& t, float y0, float y1, const Rgb& top, const Rgb& bot) {
    const float W = float(t.getSize().x), H = float(t.getSize().y);
    const sf::Color ct = draw::css(top), cb = draw::css(bot);
    auto at = [&](float y) { return lerpColor(ct, cb, js::clamp((y - y0) / (y1 - y0), 0, 1)); };
    batch_.clear();
    if (y0 > 0) batch_.rect(0, 0, W, std::min(y0, H), ct);
    const float g0 = std::max(0.f, y0), g1 = std::min(H, y1);
    if (g1 > g0) batch_.rectV(0, g0, W, g1 - g0, at(g0), at(g1));
    if (y1 < H) batch_.rect(0, std::max(0.f, y1), W, H - std::max(0.f, y1), cb);
    batch_.draw(t);
}

void Sky::drawStars(sf::RenderTarget& t, double zoom, double surfBase, double worldTopY, double horizon,
                    double daylight, double cloud, double timeSec) {
    const double nightA = (1 - daylight) * (1 - cloud * 0.9);
    if (nightA <= 0.02) return;
    const double cw = t.getSize().x;
    batch_.clear();
    for (const Star& s : stars_) {
        const double yy = worldTopY + s.y * surfBase * zoom;   // sy(py * surfBase)
        if (yy > horizon - 20) continue;
        const double a = nightA * (0.55 + 0.45 * std::sin(timeSec * 1.3 + s.phase * 20));
        const double ss = std::max(1.0, js::round(s.size * zoom / 3));
        batch_.rect(float(js::round(s.x * cw)), float(js::round(yy)), float(ss), float(ss), draw::rgba8(255, 250, 235, std::round(a * 1000) / 1000));
    }
    batch_.draw(t);
}

void Sky::drawSunMoon(sf::RenderTarget& t, double hour, double horizon, double zoom, double cloud, bool emissive) {
    const double cw = t.getView().getSize().x;   // (the emissive image is smaller, with a full-size view)
    batch_.clear();
    auto body = [&](double tt, double r, sf::Color col, sf::Color glow, double shine) {
        if (tt < 0 || tt > 1) return;
        const double x = cw * (0.1 + 0.8 * tt);
        const double y = horizon - std::sin(std::numbers::pi * tt) * std::max(120.0, horizon * 0.82) + 20;
        const double rr = r * std::max(2.0, zoom) / 3 * 3;
        if (emissive) {
            const double k = shine * (1 - cloud * 0.85);
            col = sf::Color(uint8_t(js::round(col.r * k)), uint8_t(js::round(col.g * k)), uint8_t(js::round(col.b * k)));
        } else {
            batch_.radial(float(x), float(y), float(rr * 0.5), float(rr * 3.2), glow, draw::rgba8(255, 240, 200, 0));
            col.a = uint8_t(js::round(255 * (1 - cloud * 0.75)));
        }
        // chunky pixel disc
        const double px = std::max(2.0, js::round(zoom));
        const int R = int(js::round(rr / px));
        for (int j = -R; j <= R; j++) {
            const int span = int(std::floor(std::sqrt(double(R * R - j * j))));
            batch_.rect(float(js::round(x - span * px)), float(js::round(y + j * px)), float((span * 2 + 1) * px), float(px), col);
        }
    };
    body((hour - 5.8) / 14.4, 6, draw::hex("#fff3c4"), draw::rgba8(255, 236, 170, 0.55), 1.0);
    double mt = (hour - 19) / 11;
    if (hour < 7) mt = (hour + 5) / 11;
    body(mt, 5, draw::hex("#e9eef7"), draw::rgba8(200, 215, 255, 0.18), 0.4);
    batch_.draw(t);
}

} // namespace ant
