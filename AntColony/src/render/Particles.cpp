#include "render/Particles.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "core/JsMath.h"
#include "render/Lighting.h"
#include "sim/Materials.h"
#include "sim/World.h"

namespace ant {

namespace {
// anything but air stops a particle (water too: drops and dust sink, leaves float there)
inline bool blocked(const World& w, float x, float y) {
    const int ix = int(std::floor(x)), iy = int(std::floor(y));
    if (ix < 0 || ix >= w.W || iy >= w.H) return true;
    if (iy < 0) return false;
    return w.mat[ptrdiff_t(iy) * w.W + ix] != M::AIR;
}

inline uint32_t pack(int r, int g, int b, int a = 255) {
    return uint32_t(r) | (uint32_t(g) << 8) | (uint32_t(b) << 16) | (uint32_t(a) << 24);
}

// leaf colours by season (spring: blossom petals)
const uint32_t SPRING[] = {pack(240, 208, 224), pack(248, 240, 240), pack(232, 184, 208)};
const uint32_t SUMMER[] = {pack(90, 138, 58), pack(111, 154, 64), pack(130, 160, 70)};
const uint32_t AUTUMN[] = {pack(200, 100, 42), pack(217, 144, 46), pack(184, 64, 42), pack(224, 176, 64), pack(138, 90, 42)};
} // namespace

void Particles::splash(double x, double y, bool onWater) {
    const int n = onWater ? 2 : 2 + int(rng_.next() * 2);
    for (int k = 0; k < n; k++) {
        const float life = 0.22f + rng_.nextf() * 0.18f;
        add({float(x + rng_.next() - 0.5), float(y - 0.2), (rng_.nextf() - 0.5f) * 14.f, -(6.f + rng_.nextf() * 8.f), life, life, 0.45f, 0,
             pack(200, 220, 240, 210), Kind::Drop, false});
    }
}

void Particles::dust(double x, double y, uint32_t color, int n) {
    // dust is a little paler than the soil it comes from
    const int r = int(color & 255), g = int((color >> 8) & 255), b = int((color >> 16) & 255);
    const uint32_t c = pack(r + (255 - r) * 2 / 10, g + (255 - g) * 2 / 10, b + (255 - b) * 2 / 10, 200);
    for (int k = 0; k < n; k++) {
        const float life = 0.9f + rng_.nextf() * 0.7f;
        add({float(x + rng_.next()), float(y + rng_.next()), (rng_.nextf() - 0.5f) * 5.f, -rng_.nextf() * 3.f, life, life,
             0.5f + rng_.nextf() * 0.4f, 0, c, Kind::Dust, false});
    }
}

void Particles::sparks(double x, double y, int n) {
    for (int k = 0; k < n; k++) {
        const float a = rng_.nextf() * 3.14159f, s = 15.f + rng_.nextf() * 35.f;
        const float life = 0.3f + rng_.nextf() * 0.5f;
        add({float(x + 0.5), float(y - 0.5), std::cos(a) * s, -std::sin(a) * s - 4.f, life, life, 0.5f, 0, pack(255, 232, 170), Kind::Spark,
             false});
    }
}

void Particles::ambientLeaves(const Camera& cam, const World& world, int season, double wind, double dt) {
    static const double RATE[] = {0.5, 0.35, 2.6, 0};   // per second per 100 visible cells of width
    const double top = cam.top();
    if (season < 0 || season > 3 || RATE[season] <= 0 || top > world.surfBase - 20) return;
    const double width = cam.screenW / cam.zoom;
    leafCarry_ += RATE[season] * (0.5 + std::abs(wind)) * width / 100 * dt;
    while (leafCarry_ >= 1) {
        leafCarry_ -= 1;
        const uint32_t* pal = season == 0 ? SPRING : season == 1 ? SUMMER : AUTUMN;
        const int n = season == 0 ? int(std::size(SPRING)) : season == 1 ? int(std::size(SUMMER)) : int(std::size(AUTUMN));
        const uint32_t c = pal[std::min(n - 1, int(rng_.next() * n))];
        // anywhere in the visible air, as if just let go by the trees behind (they fade in)
        const double x = cam.left() - 20 + rng_.next() * (width + 40);
        const double y = top - 2 + rng_.next() * std::max(0.0, world.surfBase - 10 - top);
        add({float(x), float(y), 0, 2.f + rng_.nextf() * 2.f, 30.f, 30.f, season == 2 ? 1.2f : 0.9f, rng_.nextf() * 6.28f, c, Kind::Leaf,
             false});
    }
}

void Particles::update(const World& world, double wind, double dt) {
    const float fdt = float(std::min(dt, 0.05));
    const float w = float(wind);
    size_t out = 0;
    for (size_t k = 0; k < list_.size(); k++) {
        P p = list_[k];
        p.life -= fdt;
        if (p.life <= 0 || p.y > world.H + 2 || p.x < -40 || p.x > world.W + 40) continue;
        if (!p.resting) {
            switch (p.kind) {
                case Kind::Drop: p.vy += 70.f * fdt; break;
                case Kind::Dust:
                    p.vy += 5.f * fdt;
                    p.vx *= std::exp(-2.f * fdt);
                    p.vy *= std::exp(-1.2f * fdt);
                    break;
                case Kind::Leaf: {
                    // falls at a few cells a second, swinging side to side, carried by the wind
                    p.phase += fdt * 2.6f;
                    p.vy += (4.5f + std::sin(p.phase * 2.f) * 1.5f - p.vy) * 2.f * fdt;
                    p.vx += (w * 22.f + std::sin(p.phase) * 7.f - p.vx) * 1.5f * fdt;
                    break;
                }
                case Kind::Spark:
                    p.vy += 55.f * fdt;
                    p.vx *= std::exp(-1.f * fdt);
                    break;
            }
            const float nx = p.x + p.vx * fdt, ny = p.y + p.vy * fdt;
            if (blocked(world, nx, ny)) {
                if (p.kind == Kind::Drop || p.kind == Kind::Spark) continue;
                if (!blocked(world, p.x, ny) && blocked(world, nx, p.y)) {
                    p.vx = 0;   // slid against a wall: keep falling
                    p.y = ny;
                } else {
                    p.resting = true;   // settles where it lies, then fades
                    p.vx = p.vy = 0;
                    p.life = std::min(p.life, p.kind == Kind::Leaf ? 2.5f + p.phase * 0.2f : 0.35f);
                }
            } else {
                p.x = nx;
                p.y = ny;
            }
        } else if (!blocked(world, p.x, p.y + 1)) {
            p.resting = false;   // the ground under it went away
        }
        list_[out++] = p;
    }
    list_.resize(out);
}

void Particles::draw(sf::RenderTarget& t, const Camera& cam, const World& world, const LightParams* lp) {
    if (list_.empty()) return;
    const double z = cam.zoom, left = cam.left(), top = cam.top();
    const double cw = cam.screenW, ch = cam.screenH;
    batch_.clear();
    for (const P& p : list_) {
        const double sx = (p.x - left) * z, sy = (p.y - top) * z;
        if (sx < -8 || sy < -8 || sx > cw + 8 || sy > ch + 8) continue;
        double r = p.color & 255, g = (p.color >> 8) & 255, b = (p.color >> 16) & 255, a = (p.color >> 24) / 255.0;
        // fade out: the last 0.3 s (leaves: 1 s; sparks over their whole life)
        a *= p.kind == Kind::Spark ? p.life / p.maxLife : std::min(1.0, p.life / (p.kind == Kind::Leaf ? 1.0 : 0.3));
        if (p.kind == Kind::Leaf) a *= std::min(1.0, (p.maxLife - p.life) / 0.6);
        if (p.kind == Kind::Spark) {
            // white-hot, cooling to orange
            const double f = p.life / p.maxLife;
            g = 140 + (g - 140) * f;
            b = 60 + (b - 60) * f;
        } else if (lp) {
            const int col = std::clamp(int(p.x), 0, world.W - 1);
            const double depth = p.y - (world.surf[size_t(col)] + 2);
            if (depth < 0) {
                r = r * lp->mult.x + lp->lift.x * 255;
                g = g * lp->mult.y + lp->lift.y * 255;
                b = b * lp->mult.z + lp->lift.z * 255;
            } else {
                const double k = Lighting::underground(depth);
                r *= k; g *= k; b *= k;
            }
        }
        const sf::Color c(uint8_t(std::clamp(r, 0.0, 255.0)), uint8_t(std::clamp(g, 0.0, 255.0)), uint8_t(std::clamp(b, 0.0, 255.0)),
                          uint8_t(std::clamp(a * 255, 0.0, 255.0)));
        const float s = float(std::max(1.0, js::round(p.size * z)));
        if (p.kind == Kind::Leaf && !p.resting) {
            // a leaf turning in the air: wider or narrower as it swings
            const float wv = float(std::max(1.0, js::round(s * (0.6 + 0.6 * std::abs(std::sin(p.phase))))));
            batch_.rect(float(js::round(sx - wv / 2)), float(js::round(sy - s / 2)), wv, s, c);
        } else if (p.kind == Kind::Spark) {
            batch_.line(float(sx), float(sy), float(sx - p.vx * z * 0.02), float(sy - p.vy * z * 0.02), s, c);
        } else {
            batch_.rect(float(js::round(sx - s / 2)), float(js::round(sy - s / 2)), s, s, c);
        }
    }
    batch_.draw(t);
}

void Particles::drawEmissive(sf::RenderTarget& t, const Camera& cam) {
    const double z = cam.zoom, left = cam.left(), top = cam.top();
    batch_.clear();
    for (const P& p : list_) {
        if (p.kind != Kind::Spark) continue;
        const double f = p.life / p.maxLife;
        const sf::Color c(255, uint8_t(140 + 100 * f), uint8_t(60 + 120 * f));
        const double sx = (p.x - left) * z, sy = (p.y - top) * z;
        batch_.line(float(sx), float(sy), float(sx - p.vx * z * 0.03), float(sy - p.vy * z * 0.03), float(std::max(4.0, p.size * z * 2)),
                    sf::Color(uint8_t(c.r * f), uint8_t(c.g * f), uint8_t(c.b * f)));
    }
    batch_.draw(t);
}

} // namespace ant
