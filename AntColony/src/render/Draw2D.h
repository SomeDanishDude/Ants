#pragma once
// Small batched 2D drawing layer over SFML vertex arrays: the subset of the HTML canvas API the
// web renderer used (rects, gradients, circles/ellipses, triangles, thick lines, curves).
#include <vector>

#include "core/Color.h"
#include "render/Sfml.h"

namespace ant::draw {

// Canvas-style colour from a float RGB triple: components truncated like `c | 0`, alpha 0..1.
sf::Color css(const Rgb& c, double a = 1.0);
sf::Color rgba8(int r, int g, int b, double a = 1.0);
inline sf::Color hex(std::string_view h, double a = 1.0) { return css(hexRgb(h), a); }
// Packed 0xAABBGGRR (the world/LUT format) -> sf::Color.
inline sf::Color fromU32(uint32_t c) { return sf::Color(uint8_t(c), uint8_t(c >> 8), uint8_t(c >> 16), uint8_t(c >> 24)); }

class Batch {
public:
    Batch() : va_(sf::PrimitiveType::Triangles) {}

    void clear() { va_.clear(); }
    bool empty() const { return va_.getVertexCount() == 0; }
    void draw(sf::RenderTarget& t, const sf::RenderStates& st = sf::RenderStates::Default) const { if (!empty()) t.draw(va_, st); }

    void tri(sf::Vector2f a, sf::Vector2f b, sf::Vector2f c, sf::Color col);
    void tri(sf::Vector2f a, sf::Color ca, sf::Vector2f b, sf::Color cb, sf::Vector2f c, sf::Color cc);
    void quad(sf::Vector2f a, sf::Vector2f b, sf::Vector2f c, sf::Vector2f d, sf::Color col);   // a-b-c-d in order
    void rect(float x, float y, float w, float h, sf::Color col);
    void rectV(float x, float y, float w, float h, sf::Color top, sf::Color bottom);   // vertical gradient
    void circle(float cx, float cy, float r, sf::Color col);
    void ellipse(float cx, float cy, float rx, float ry, float rotation, sf::Color col);
    // Radial band from r0 (colour c0) to r1 (colour c1); with r0 > 0 the inside is filled with c0.
    void radial(float cx, float cy, float r0, float r1, sf::Color c0, sf::Color c1);
    void line(float x0, float y0, float x1, float y1, float width, sf::Color col);   // butt caps
    void polyline(const std::vector<sf::Vector2f>& pts, float width, sf::Color col);  // joints filled
    void quadCurve(sf::Vector2f p0, sf::Vector2f ctrl, sf::Vector2f p1, float width, sf::Color col);
    void roundRect(float x, float y, float w, float h, float r, sf::Color col);

private:
    static int segmentsFor(float r);
    sf::VertexArray va_;
};

} // namespace ant::draw
