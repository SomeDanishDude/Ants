#include "render/WeatherFx.h"

#include <algorithm>
#include <cmath>

#include "core/JsMath.h"
#include "render/Effects.h"
#include "render/Particles.h"
#include "render/WorldView.h"
#include "sim/Materials.h"
#include "sim/Weather.h"
#include "sim/World.h"

namespace ant {

void WeatherFx::preFrame(const Weather& w) {
    if (w.lightning && w.lightning->t > 12) {
        flash_ = 1;
        flashX_ = w.lightning->x;
    }
}

void WeatherFx::draw(sf::RenderTarget& t, const Camera& cam, const WorldView& view, const World& world,
                     const Weather& w, double realDt, double light, Effects& effects, double flashOverlay, bool bloom,
                     Particles* particles) {
    const double z = cam.zoom, left = cam.left(), top = cam.top();
    auto sx = [&](double wx) { return float((wx - left) * z); };
    auto sy = [&](double wy) { return float((wy - top) * z); };
    const float cw = float(t.getSize().x), ch = float(t.getSize().y);
    const double rate = w.rain;
    const bool snow = w.precipSnow;
    const double fdt = std::min(realDt, 0.05) * 60;
    const double vspd = snow ? 0.35 : 3.2;
    if (rate > 0.02) {
        const double want = rate * (view.vw / 100.0) * (snow ? 9 : 14) * fdt;
        int n = int(std::floor(want + rng_.next()));
        while (n-- > 0) precip_.push_back({view.x0 + rng_.next() * view.vw, view.y0 - 6 + rng_.next() * 4, rng_.next()});
    }
    const double wind = w.wind * w.windDir * (snow ? 0.6 : 1.1);
    const float lw = float(std::max(1.0, z * 0.35));
    const sf::Color rainC = draw::rgba8(190, 205, 225, std::round((0.35 + light * 0.25) * 100) / 100);
    const sf::Color snowC = draw::rgba8(250, 252, 255, 0.9);
    batch_.clear();
    std::vector<Drop> keep;
    keep.reserve(precip_.size());
    for (Drop& p : precip_) {
        p.y += vspd * (0.7 + p.s * 0.6) * fdt;
        p.x += (wind + (snow ? std::sin(p.y * 0.2 + p.s * 9) * 0.3 : 0)) * fdt;
        const int ix = int(p.x), iy = int(p.y);   // `| 0` (values are in range)
        if (iy >= 0 && ix >= 0 && ix < world.W && iy < world.H && world.mat[ptrdiff_t(iy) * world.W + ix] != M::AIR) {
            const bool onWater = world.mat[ptrdiff_t(iy) * world.W + ix] == M::WATER;
            // G4: droplets jump up where the rain lands (the little ripple stays on water)
            if (!snow && particles && rng_.next() < 0.35) particles->splash(p.x, p.y - 1, onWater);
            if (!snow && (!particles || onWater) && rng_.next() < 0.3) {
                Effect e;
                e.kind = Effect::Kind::Splash; e.x = p.x; e.y = p.y - 1; e.t = 6; e.T = 6;
                effects.add(e);
            }
            continue;
        }
        if (iy >= world.H || p.y > view.y0 + view.vh + 4) continue;
        keep.push_back(p);
        if (snow && particles) {
            // G4: flakes of different sizes; the big ones are little crosses
            const float s = float(std::max(1.0, js::round(z * (0.35 + p.s * 0.55))));
            const sf::Color c = draw::rgba8(250, 252, 255, 0.65 + p.s * 0.33);
            const float fx = sx(p.x), fy = sy(p.y);
            if (p.s > 0.95 && s >= 2) {
                batch_.rect(fx - s, fy, s * 3, s, c);
                batch_.rect(fx, fy - s, s, s * 3, c);
            } else {
                batch_.rect(fx, fy, s, s, c);
            }
        } else if (snow) {
            const float s = float(std::max(1.0, z * 0.6));
            batch_.rect(sx(p.x), sy(p.y), s, s, snowC);
        } else {
            batch_.line(sx(p.x), sy(p.y), sx(p.x - wind * 1.5), sy(p.y - 4), lw, rainC);
        }
    }
    precip_ = keep.size() > 6000 ? std::vector<Drop>(keep.end() - 6000, keep.end()) : std::move(keep);

    // lightning: a soft blue halo of wider strokes under the bright core (or the bloom's glow)
    if (w.lightning) {
        const Lightning& L = *w.lightning;
        if (L.t > 12) { flash_ = 1; flashX_ = L.x; }
        std::vector<sf::Vector2f> pts;
        for (const auto& p : L.path) pts.push_back({sx(p[0]), sy(p[1])});
        const float core = float(std::max(2.0, z * 0.8));
        if (!bloom)
            for (int k = 3; k >= 1; k--) batch_.polyline(pts, core + 6.f * k, draw::rgba8(200, 210, 255, 0.9 * 0.12));
        batch_.polyline(pts, core, draw::rgba8(255, 255, 230, 0.95));
    }
    if (flash_ > 0.01) {
        batch_.rect(0, 0, cw, ch, draw::rgba8(235, 240, 255, std::round(flash_ * 0.55 * flashOverlay * 1000) / 1000));
        flash_ *= std::pow(0.82, fdt);
    }
    // fog
    if (w.fog > 0.03) {
        const float hy = sy(world.surfBase);
        const float y0 = float(hy - 120 * z / 3), h = float(140 * z / 3);
        const double a1 = std::round(w.fog * 0.55 * 1000) / 1000, a2 = std::round(w.fog * 0.25 * 1000) / 1000;
        batch_.rectV(0, y0, cw, h * 0.6f, draw::rgba8(225, 230, 235, 0), draw::rgba8(225, 230, 235, a1));
        batch_.rectV(0, y0 + h * 0.6f, cw, h * 0.4f, draw::rgba8(225, 230, 235, a1), draw::rgba8(225, 230, 235, a2));
    }
    batch_.draw(t);
}

void WeatherFx::drawEmissive(sf::RenderTarget& t, const Camera& cam, const Weather& w) {
    if (!w.lightning) return;
    const double z = cam.zoom, left = cam.left(), top = cam.top();
    std::vector<sf::Vector2f> pts;
    for (const auto& p : w.lightning->path) pts.push_back({float((p[0] - left) * z), float((p[1] - top) * z)});
    batch_.clear();
    batch_.polyline(pts, float(std::max(6.0, z * 2)), draw::rgba8(230, 236, 255, 1));   // wide: the image is small
    batch_.draw(t);
}

} // namespace ant
