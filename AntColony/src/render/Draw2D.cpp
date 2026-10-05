#include "render/Draw2D.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "core/JsMath.h"

namespace ant::draw {

static uint8_t alpha8(double a) { return uint8_t(js::clamp(js::round(a * 255.0), 0, 255)); }

sf::Color css(const Rgb& c, double a) {
    return sf::Color(uint8_t(js::toInt32(c[0]) & 255), uint8_t(js::toInt32(c[1]) & 255), uint8_t(js::toInt32(c[2]) & 255), alpha8(a));
}

sf::Color rgba8(int r, int g, int b, double a) { return sf::Color(uint8_t(r), uint8_t(g), uint8_t(b), alpha8(a)); }

void Batch::tri(sf::Vector2f a, sf::Vector2f b, sf::Vector2f c, sf::Color col) {
    va_.append(sf::Vertex{a, col});
    va_.append(sf::Vertex{b, col});
    va_.append(sf::Vertex{c, col});
}

void Batch::tri(sf::Vector2f a, sf::Color ca, sf::Vector2f b, sf::Color cb, sf::Vector2f c, sf::Color cc) {
    va_.append(sf::Vertex{a, ca});
    va_.append(sf::Vertex{b, cb});
    va_.append(sf::Vertex{c, cc});
}

void Batch::quad(sf::Vector2f a, sf::Vector2f b, sf::Vector2f c, sf::Vector2f d, sf::Color col) {
    tri(a, b, c, col);
    tri(a, c, d, col);
}

void Batch::rect(float x, float y, float w, float h, sf::Color col) {
    if (w <= 0 || h <= 0) return;
    quad({x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}, col);
}

void Batch::rectV(float x, float y, float w, float h, sf::Color top, sf::Color bottom) {
    if (w <= 0 || h <= 0) return;
    tri({x, y}, top, {x + w, y}, top, {x + w, y + h}, bottom);
    tri({x, y}, top, {x + w, y + h}, bottom, {x, y + h}, bottom);
}

int Batch::segmentsFor(float r) { return std::clamp(int(r * 1.2f) + 12, 12, 96); }

void Batch::circle(float cx, float cy, float r, sf::Color col) { ellipse(cx, cy, r, r, 0, col); }

void Batch::ellipse(float cx, float cy, float rx, float ry, float rotation, sf::Color col) {
    if (rx <= 0 || ry <= 0) return;
    const int n = segmentsFor(std::max(rx, ry));
    const float cr = std::cos(rotation), sr = std::sin(rotation);
    auto pt = [&](int k) {
        const float t = float(k) / n * 2.f * std::numbers::pi_v<float>;
        const float ex = rx * std::cos(t), ey = ry * std::sin(t);
        return sf::Vector2f(cx + ex * cr - ey * sr, cy + ex * sr + ey * cr);
    };
    sf::Vector2f prev = pt(0);
    for (int k = 1; k <= n; k++) {
        const sf::Vector2f p = pt(k);
        tri({cx, cy}, prev, p, col);
        prev = p;
    }
}

void Batch::radial(float cx, float cy, float r0, float r1, sf::Color c0, sf::Color c1) {
    const int n = segmentsFor(r1);
    for (int k = 0; k < n; k++) {
        const float a0 = float(k) / n * 2.f * std::numbers::pi_v<float>, a1 = float(k + 1) / n * 2.f * std::numbers::pi_v<float>;
        const sf::Vector2f i0(cx + r0 * std::cos(a0), cy + r0 * std::sin(a0)), i1(cx + r0 * std::cos(a1), cy + r0 * std::sin(a1));
        const sf::Vector2f o0(cx + r1 * std::cos(a0), cy + r1 * std::sin(a0)), o1(cx + r1 * std::cos(a1), cy + r1 * std::sin(a1));
        if (r0 > 0) tri({cx, cy}, c0, i0, c0, i1, c0);
        tri(i0, c0, o0, c1, o1, c1);
        tri(i0, c0, o1, c1, i1, c0);
    }
}

void Batch::line(float x0, float y0, float x1, float y1, float width, sf::Color col) {
    const float dx = x1 - x0, dy = y1 - y0;
    const float len = std::sqrt(dx * dx + dy * dy);
    if (len < 1e-6f) return;
    const float nx = -dy / len * width * 0.5f, ny = dx / len * width * 0.5f;
    quad({x0 + nx, y0 + ny}, {x1 + nx, y1 + ny}, {x1 - nx, y1 - ny}, {x0 - nx, y0 - ny}, col);
}

void Batch::polyline(const std::vector<sf::Vector2f>& pts, float width, sf::Color col) {
    for (size_t k = 1; k < pts.size(); k++) line(pts[k - 1].x, pts[k - 1].y, pts[k].x, pts[k].y, width, col);
    // fill the joints so bends have no notches
    if (width > 1.5f)
        for (size_t k = 1; k + 1 < pts.size(); k++) circle(pts[k].x, pts[k].y, width * 0.5f, col);
}

void Batch::roundRect(float x, float y, float w, float h, float r, sf::Color col) {
    r = std::min({r, w / 2, h / 2});
    if (r <= 0.5f) { rect(x, y, w, h, col); return; }
    rect(x + r, y, w - 2 * r, h, col);
    rect(x, y + r, r, h - 2 * r, col);
    rect(x + w - r, y + r, r, h - 2 * r, col);
    const int n = 8;
    const float PI = std::numbers::pi_v<float>;
    const sf::Vector2f centers[4] = {{x + r, y + r}, {x + w - r, y + r}, {x + w - r, y + h - r}, {x + r, y + h - r}};
    const float start[4] = {PI, PI * 1.5f, 0, PI * 0.5f};
    for (int k = 0; k < 4; k++) {
        for (int s = 0; s < n; s++) {
            const float a0 = start[k] + PI * 0.5f * s / n, a1 = start[k] + PI * 0.5f * (s + 1) / n;
            tri(centers[k], {centers[k].x + r * std::cos(a0), centers[k].y + r * std::sin(a0)}, {centers[k].x + r * std::cos(a1), centers[k].y + r * std::sin(a1)}, col);
        }
    }
}

void Batch::quadCurve(sf::Vector2f p0, sf::Vector2f c, sf::Vector2f p1, float width, sf::Color col) {
    std::vector<sf::Vector2f> pts;
    const int n = 16;
    for (int k = 0; k <= n; k++) {
        const float t = float(k) / n, u = 1 - t;
        pts.push_back({u * u * p0.x + 2 * u * t * c.x + t * t * p1.x, u * u * p0.y + 2 * u * t * c.y + t * t * p1.y});
    }
    polyline(pts, width, col);
}

} // namespace ant::draw
