#pragma once
// Drawing for the UI: layered draw lists (shapes, text, pixel icons, clipping) and a Painter that
// works in CSS pixels (scaled by the DPI factor) with the web version's text metrics: line boxes of
// line-height "normal" (rounded ascent + descent), letter spacing, wrapping rich text.
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "render/Draw2D.h"
#include "render/Sfml.h"
#include "ui/Fonts.h"
#include "ui/Theme.h"

namespace ant {
class IconAtlas;
}

namespace ant::ui {

struct Rect {
    float x = 0, y = 0, w = 0, h = 0;
    float r() const { return x + w; }
    float b() const { return y + h; }
    bool contains(float px, float py) const { return px >= x && py >= y && px < x + w && py < y + h; }
    Rect inset(float d) const { return {x + d, y + d, w - 2 * d, h - 2 * d}; }
    Rect inset(float dx, float dy) const { return {x + dx, y + dy, w - 2 * dx, h - 2 * dy}; }
};

// Commands for one layer, drawn in order. Coordinates are device pixels.
class DrawList {
public:
    void clear();
    draw::Batch& shapes();
    void text(const sf::Text* t, sf::Vector2f pos);   // a cached text (Painter) drawn at pos
    sf::VertexArray& icons();                              // quads using the icon atlas texture
    sf::VertexArray& textured(const sf::Texture* tex);     // quads using another texture
    void pushClip(const sf::FloatRect& deviceRect);
    void popClip();
    void render(sf::RenderTarget& target, const sf::Texture& iconTexture) const;

private:
    enum class K : uint8_t { Shapes, Text, Icons, Textured, Clip, Unclip };
    struct Cmd { K kind; size_t index; };
    std::vector<Cmd> cmds_;
    std::vector<draw::Batch> batches_;
    std::vector<std::pair<const sf::Text*, sf::Vector2f>> texts_;
    std::vector<sf::VertexArray> verts_;
    std::vector<const sf::Texture*> vertTex_;
    std::vector<sf::FloatRect> clips_;
    std::vector<size_t> clipStack_;
    size_t usedBatches_ = 0, usedVerts_ = 0;
};

struct TextStyle {
    Face face = Face::Sans;
    float size = 13;                 // CSS px
    sf::Color color = theme::ink;
    float ls = 0;                    // letter spacing, CSS px
};

class Painter {
public:
    Painter(const Fonts& fonts, const IconAtlas& icons);

    void begin(float scale);
    void target(DrawList& dl) { dl_ = &dl; }
    DrawList& list() { return *dl_; }
    float scale() const { return s_; }
    const Fonts& fonts() const { return fonts_; }
    float px(float css) const { return css * s_; }         // CSS -> device
    float alpha = 1;                                        // multiplies every colour (fades)

    // shapes (CSS px)
    void rect(const Rect& r, sf::Color c);
    void roundRect(const Rect& r, float radius, sf::Color c);
    void roundRectLine(const Rect& r, float radius, float width, sf::Color c);
    // a CSS box: background + 1px (or `line`) border, border-box sizing
    void box(const Rect& r, float radius, sf::Color fill, sf::Color line = sf::Color::Transparent, float lineW = 1);
    void shadow(const Rect& r, float radius, float dy, float blur, sf::Color c);   // box-shadow (outside only)
    void polygon(const std::vector<sf::Vector2f>& pts, sf::Color c);               // convex, CSS px
    void line(float x0, float y0, float x1, float y1, float width, sf::Color c);
    void polyline(const std::vector<sf::Vector2f>& pts, float width, sf::Color c);
    void circle(float cx, float cy, float r, sf::Color c);
    // CSS radial-gradient(ellipse at center, inner, outer) over a rectangle (farthest-corner size)
    void radialGradient(const Rect& r, sf::Color inner, sf::Color outer);
    void ring(float cx, float cy, float r, float width, sf::Color c, float dash = 0);   // dash > 0: dashed (CSS px)
    void ellipseArc(float cx, float cy, float rx, float ry, float a0, float a1, float width, sf::Color c, float dash = 0);

    // text (CSS px). yTop is the top of the line box; returns the advance width.
    unsigned pixelSize(const TextStyle& st) const;
    float lineHeight(const TextStyle& st) const;            // CSS line-height: normal
    float ascent(const TextStyle& st) const;                 // top of line box -> baseline
    float width(const TextStyle& st, std::string_view utf8) const;
    float text(const TextStyle& st, float x, float yTop, std::string_view utf8, float lineH = 0);
    // Text turned to read bottom-to-top (CSS writing-mode: vertical-rl + rotate 180deg); x/y = top-left of its box.
    void textVertical(const TextStyle& st, float x, float y, std::string_view utf8);
    // Text clipped with an ellipsis to maxW.
    std::string fit(const TextStyle& st, std::string_view utf8, float maxW) const;

    // pixel icons (crisp: drawn at a whole multiple of 16 device px when possible)
    void icon(std::string_view id, float x, float y, float size, sf::Color tint = sf::Color::White);
    float iconSize(float css) const;                         // the size actually used, in CSS px

    void pushClip(const Rect& r);
    void popClip();

private:
    sf::Color fade(sf::Color c) const { c.a = uint8_t(c.a * alpha + 0.5f); return c; }
    const sf::Texture& shadowTexture(int radius, int blur, int& margin);

    const Fonts& fonts_;
    const IconAtlas& icons_;
    DrawList* dl_ = nullptr;
    float s_ = 1;
    std::map<std::pair<int, int>, std::pair<std::unique_ptr<sf::Texture>, int>> shadows_;
    // Laid-out texts reused across frames (glyph and kerning lookups are the costly part); the
    // key holds face, size, spacing, colour and the string. Entries unused for a while are dropped.
    struct CachedText { std::unique_ptr<sf::Text> text; float width = 0; uint32_t used = 0; };
    const CachedText& cached(const TextStyle& st, std::string_view utf8, sf::Color color);
    mutable std::unordered_map<std::string, CachedText> texts_;
    mutable std::unordered_map<std::string, float> widths_;   // device px, by face/size/spacing/string
    uint32_t frame_ = 0;
    mutable std::string key_;                          // scratch
};

// Rich text: a tiny markup for the web version's innerHTML strings.
//   <b>bold</b>  <i>italic</i>  <bad>red bold</bad>  <muted>grey</muted>  <br>  {icon:name}
// Laid out once, then drawn; wraps at spaces when maxWidth > 0.
class RichText {
public:
    void layout(const Painter& p, const TextStyle& base, std::string_view markup, float maxWidth, float lineHeight = 0);
    void draw(Painter& p, float x, float y) const;
    float width = 0, height = 0;
    int lines = 0;

private:
    struct Piece { TextStyle st; std::string text, icon; float x = 0, w = 0; int line = 0; };
    std::vector<Piece> pieces_;
    float lineH_ = 0, iconSize_ = 16;
    TextStyle base_;
};

std::u32string utf32(std::string_view utf8);

} // namespace ant::ui
