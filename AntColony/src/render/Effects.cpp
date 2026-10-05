#include "render/Effects.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace ant {

void Effects::draw(sf::RenderTarget& t, const Camera& cam) {
    const double z = cam.zoom, left = cam.left(), top = cam.top();
    auto sx = [&](double wx) { return float((wx - left) * z); };
    auto sy = [&](double wy) { return float((wy - top) * z); };
    fill_.clear();
    rings_.clear();
    std::vector<Effect> keep;
    keep.reserve(list_.size());
    for (Effect& e : list_) {
        e.t -= 1;
        if (e.t <= 0) continue;
        keep.push_back(e);
        if (e.kind == Effect::Kind::Splash) {
            const sf::Color c = draw::rgba8(200, 220, 240, 0.6);
            const double r = (6 - e.t) * 0.4;
            const float s = float(std::max(1.0, z * 0.5));
            fill_.rect(sx(e.x - r), sy(e.y), s, s, c);
            fill_.rect(sx(e.x + r), sy(e.y), s, s, c);
        } else if (e.kind == Effect::Kind::Ring) {
            const sf::Color c = e.color ? draw::fromU32(e.color) : draw::rgba8(255, 220, 120, 0.8);
            const double R = e.r0 * z * (1 + double(e.T - e.t) / e.T);
            // stroked circle, line width 2
            const int n = std::clamp(int(R * 0.8) + 16, 16, 96);
            std::vector<sf::Vector2f> pts;
            for (int k = 0; k <= n; k++) {
                const double a = double(k) / n * 2 * std::numbers::pi;
                pts.push_back({float(sx(e.x) + R * std::cos(a)), float(sy(e.y) + R * std::sin(a))});
            }
            rings_.polyline(pts, 2, c);
        } else {
            // a little pale wisp rising from where an ant died
            const double p = 1 - double(e.t) / e.T, s = std::max(2.0, z * 0.5);
            const sf::Color c = draw::rgba8(245, 240, 230, std::round(0.75 * (1 - p) * 1000) / 1000);
            const double x = sx(e.x + 0.5) + std::sin(p * 9) * s, y = sy(e.y) - p * 10 * s;
            fill_.rect(float(x - s / 2), float(y - s * 1.5), float(s), float(s * 3), c);
            fill_.rect(float(x - s * 1.5), float(y - s / 2), float(s * 3), float(s), c);
        }
    }
    list_ = keep.size() > 400 ? std::vector<Effect>(keep.end() - 400, keep.end()) : std::move(keep);
    fill_.draw(t);
    rings_.draw(t);
}

void Effects::drawEmissive(sf::RenderTarget& t, const Camera& cam) {
    const double z = cam.zoom, left = cam.left(), top = cam.top();
    fill_.clear();
    for (const Effect& e : list_) {
        if (e.kind != Effect::Kind::Soul) continue;
        // the same wisp as in draw(), glowing
        const double p = 1 - double(e.t) / e.T, s = std::max(2.0, z * 0.5);
        const double k = 0.55 * (1 - p);
        const sf::Color c(uint8_t(std::round(245 * k)), uint8_t(std::round(240 * k)), uint8_t(std::round(230 * k)));
        const double x = (e.x + 0.5 - left) * z + std::sin(p * 9) * s, y = (e.y - top) * z - p * 10 * s;
        fill_.rect(float(x - s / 2), float(y - s * 1.5), float(s), float(s * 3), c);
        fill_.rect(float(x - s * 1.5), float(y - s / 2), float(s * 3), float(s), c);
    }
    fill_.draw(t);
}

} // namespace ant
