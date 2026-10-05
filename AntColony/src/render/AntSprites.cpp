#include "render/AntSprites.h"

#include <cmath>
#include <numbers>

#include <string>

#include "core/Color.h"
#include "core/JsMath.h"
#include "sim/Data.h"

namespace ant {

namespace {

struct Shape {
    bool ellipse;
    double cx, cy, rx, ry;   // ellipse
    double x0, y0, x1, y1;   // line
    int part;
};

Shape E(double s, double cx, double cy, double rx, double ry, int part) { return {true, cx * s, cy * s, rx * s, ry * s, 0, 0, 0, 0, part}; }
Shape L(double s, double x0, double y0, double x1, double y1, int part) { return {false, 0, 0, 0, 0, x0 * s, y0 * s, x1 * s, y1 * s, part}; }

// Shapes in template space (facing +x, y down) for both leg frames.
std::array<std::vector<Shape>, 2> shapesFor(Caste kind, double s) {
    std::vector<Shape> legsA = {L(s, -0.1, 0.0, -1.5, 1.4, 3), L(s, 0.25, 0.1, 0.35, 1.5, 3), L(s, 0.6, 0.0, 1.9, 1.3, 3)};
    std::vector<Shape> legsB = {L(s, -0.1, 0.0, -0.8, 1.5, 3), L(s, 0.25, 0.1, 1.1, 1.5, 3), L(s, 0.6, 0.0, 1.2, 1.45, 3)};
    std::vector<Shape> body;
    if (kind == Caste::Queen) {
        body = {E(s, 2.1, -0.75, 0.8, 0.75, 0), E(s, 0.3, -0.55, 1.25, 0.82, 1), E(s, -1.0, -0.3, 0.5, 0.5, 1), E(s, -3.4, -0.7, 2.2, 1.35, 2),
                L(s, 2.5, -1.3, 3.4, -2.2, 3)};
        legsA = {L(s, -0.3, 0, -1.9, 1.6, 3), L(s, 0.3, 0.15, 0.4, 1.7, 3), L(s, 0.8, 0, 2.2, 1.5, 3)};
        legsB = {L(s, -0.3, 0, -1.1, 1.7, 3), L(s, 0.3, 0.15, 1.3, 1.7, 3), L(s, 0.8, 0, 1.6, 1.65, 3)};
    } else if (kind == Caste::Soldier) {
        body = {E(s, 2.0, -0.75, 1.1, 1.0, 0), L(s, 3.0, -0.3, 3.6, -0.1, 0), E(s, 0.25, -0.4, 1.0, 0.65, 1), E(s, -0.95, -0.15, 0.45, 0.45, 1),
                E(s, -2.5, -0.5, 1.45, 1.05, 2), L(s, 2.6, -1.6, 3.5, -2.4, 3)};
    } else if (kind == Caste::Male || kind == Caste::Princess) {
        const bool big = kind == Caste::Princess;
        body = {E(s, 1.7, -0.6, 0.6, 0.6, 0), E(s, 0.25, -0.45, 1.1, 0.72, 1), E(s, -0.95, -0.15, 0.45, 0.45, 1),
                E(s, big ? -2.8 : -2.3, -0.5, big ? 1.9 : 1.3, big ? 1.15 : 0.85, 2), E(s, -1.6, -1.75, 2.9, 0.62, 5), L(s, 2.0, -1.0, 2.9, -1.9, 3)};
    } else {
        body = {E(s, 1.75, -0.6, 0.7, 0.66, 0), E(s, 0.25, -0.35, 0.95, 0.62, 1), E(s, -0.85, -0.15, 0.45, 0.45, 1), E(s, -2.4, -0.45, 1.45, 1.0, 2),
                L(s, 2.1, -1.1, 3.0, -2.1, 3)};
    }
    std::array<std::vector<Shape>, 2> out{body, body};
    out[0].insert(out[0].end(), legsA.begin(), legsA.end());
    out[1].insert(out[1].end(), legsB.begin(), legsB.end());
    return out;
}

bool inside(const Shape& sh, double x, double y) {
    if (sh.ellipse) {
        const double dx = (x - sh.cx) / sh.rx, dy = (y - sh.cy) / sh.ry;
        return dx * dx + dy * dy <= 1;
    }
    const double vx = sh.x1 - sh.x0, vy = sh.y1 - sh.y0;
    const double t = js::clamp(((x - sh.x0) * vx + (y - sh.y0) * vy) / (vx * vx + vy * vy), 0, 1);
    const double px = sh.x0 + vx * t - x, py = sh.y0 + vy * t - y;
    return px * px + py * py <= 0.2;
}

AntSprite raster(const std::vector<Shape>& shapes, int dirIdx) {
    const double PI = std::numbers::pi;
    const double phi = dirIdx * PI / 8;
    const bool mirror = dirIdx > 4 && dirIdx < 12;
    const double th = mirror ? phi - PI : phi;
    const double c = std::cos(-th), s = std::sin(-th);
    AntSprite out;
    for (int py = -6; py <= 6; py++) {
        for (int px = -7; px <= 7; px++) {
            double tx = px * c - py * s;
            const double ty = px * s + py * c;
            if (mirror) tx = -tx;
            // body parts win over legs, legs over wings
            int part = -1, prio = 99;
            for (const Shape& sh : shapes) {
                if (!inside(sh, tx, ty)) continue;
                const int p = sh.part == 5 ? 4 : sh.part;
                if (p < prio) { prio = p; part = sh.part; }
            }
            if (part < 0) continue;
            // a glossy highlight on the top of the gaster / head
            if (part == 2 || part == 0) {
                for (const Shape& g : shapes) {
                    if (g.part != part || !g.ellipse) continue;
                    if (ty < g.cy - g.ry * 0.45 && tx < g.cx + g.rx * 0.2) part = part == 2 ? 4 : 6;
                    break;
                }
            }
            out.px.push_back({int8_t(px), int8_t(py), uint8_t(part)});
        }
    }
    // mouth point for carried items
    const double mx = 2.7, my = -0.3;
    const double rx = mirror ? -mx : mx;
    const double cc = std::cos(th), ss = std::sin(th);
    out.mouthX = int(js::round(rx * cc - my * ss));
    out.mouthY = int(js::round(rx * ss + my * cc));
    return out;
}

uint32_t mk(const std::string& h, double light) {
    const Rgb c = hexRgb(h);
    if (light) { const Rgb m = mixRgb(c, {205, 170, 125}, light); return rgba(m[0], m[1], m[2]); }
    return rgba(c[0], c[1], c[2]);
}

Palette7 makePal(const SpeciesColors& col, double light) {
    const Rgb gl = mixRgb(hexRgb(col.gaster), {255, 255, 255}, 0.22 + light * 0.3);
    const Rgb hl = mixRgb(hexRgb(col.head), {255, 255, 255}, 0.18 + light * 0.3);
    return {mk(col.head, light), mk(col.thorax, light), mk(col.gaster, light), mk(col.legs, light), rgba(gl[0], gl[1], gl[2]),
            rgba(214, 224, 232), rgba(hl[0], hl[1], hl[2])};
}

} // namespace

AntSprites buildAntSprites(const Species& species) {
    AntSprites out;
    const double s = species.size;
    const double scale[size_t(Caste::Count)] = {s * 0.95, s * 1.1, s * 1.0, s * 0.85, s * 1.0};   // worker soldier queen male princess
    for (size_t k = 0; k < size_t(Caste::Count); k++) {
        const auto frames = shapesFor(Caste(k), scale[k]);
        for (int d = 0; d < 16; d++) {
            out.sprites[k][size_t(d)][0] = raster(frames[0], d);
            out.sprites[k][size_t(d)][1] = raster(frames[1], d);
        }
    }
    out.pal = makePal(species.colors, 0);
    out.palCallow = makePal(species.colors, 0.5);
    out.palMale = out.pal;
    for (size_t k = 0; k < 3; k++) out.palMale[k] = blendU32(out.pal[k], 0xff000000u, 0.25);
    return out;
}

const Palette7& rolePalette(Role r) {
    static const auto PALS = [] {
        std::array<Palette7, size_t(Role::Count)> p{};
        for (size_t k = 0; k < p.size(); k++) {
            const Rgb c = hexRgb(roleInfo(Role(k)).color);
            auto sh = [&](double f) { const Rgb x = shadeRgb(c, f); return rgba(x[0], x[1], x[2]); };
            p[k] = {sh(0.9), sh(1), sh(0.78), sh(0.45), sh(1.18), rgba(214, 224, 232), sh(1.12)};
        }
        return p;
    }();
    return PALS[size_t(r)];
}

uint32_t roleColor(Role r) {
    const Rgb c = hexRgb(roleInfo(r).color);
    return rgba(c[0], c[1], c[2]);
}

} // namespace ant
