#include "render/IconAtlas.h"

#include <vector>

namespace ant {

bool IconAtlas::build() {
    const auto& ids = iconIds();
    const int rows = (int(ids.size()) + COLS - 1) / COLS;
    const unsigned W = unsigned(COLS * ICON_SIZE), H = unsigned(rows * ICON_SIZE);
    std::vector<uint32_t> px(size_t(W) * H, 0);
    for (size_t k = 0; k < ids.size(); k++) {
        const IconImage img = iconImage(ids[k]);
        const int cx = int(k) % COLS * ICON_SIZE, cy = int(k) / COLS * ICON_SIZE;
        for (int y = 0; y < ICON_SIZE; y++)
            for (int x = 0; x < ICON_SIZE; x++) px[size_t(cy + y) * W + size_t(cx + x)] = img.px[size_t(y * ICON_SIZE + x)];
        cell_[ids[k]] = {cx, cy};
    }
    ok_ = tex_.resize({W, H});
    if (ok_) {
        tex_.update(reinterpret_cast<const std::uint8_t*>(px.data()));
        tex_.setSmooth(false);
    }
    return ok_;
}

void IconAtlas::add(sf::VertexArray& va, const std::string& id, float x, float y, float size, sf::Color tint) const {
    auto it = cell_.find(id);
    if (it == cell_.end()) it = cell_.find("dot");
    if (it == cell_.end()) return;
    const float u0 = float(it->second.x), v0 = float(it->second.y), u1 = u0 + ICON_SIZE, v1 = v0 + ICON_SIZE;
    const sf::Vertex a{{x, y}, tint, {u0, v0}}, b{{x + size, y}, tint, {u1, v0}}, c{{x + size, y + size}, tint, {u1, v1}}, d{{x, y + size}, tint, {u0, v1}};
    va.append(a); va.append(b); va.append(c);
    va.append(a); va.append(c); va.append(d);
}

bool IconAtlas::saveSheet(const std::filesystem::path& path, const sf::Font* font, int scale) const {
    if (!ok_) return false;
    const auto& ids = iconIds();
    const int cellW = ICON_SIZE * scale + 70, cellH = ICON_SIZE * scale + 34;
    const int rows = (int(ids.size()) + COLS - 1) / COLS;
    sf::RenderTexture rt;
    if (!rt.resize({unsigned(COLS * cellW + 20), unsigned(rows * cellH + 20)})) return false;
    rt.clear(sf::Color(0xf3, 0xec, 0xdc));
    // half of each cell shows the icon on the dark marker pill colour, so both backgrounds are checked
    sf::VertexArray bg(sf::PrimitiveType::Triangles), icons(sf::PrimitiveType::Triangles);
    for (size_t k = 0; k < ids.size(); k++) {
        const float x = 10.f + float(int(k) % COLS * cellW), y = 10.f + float(int(k) / COLS * cellH);
        const float s = float(ICON_SIZE * scale);
        const sf::Color dark(22, 19, 15);
        const float dx = x + s + 8;
        const sf::Vertex q[6] = {{{dx, y}, dark}, {{dx + s * 0.5f + 8, y}, dark}, {{dx + s * 0.5f + 8, y + s * 0.5f + 8}, dark},
                                 {{dx, y}, dark}, {{dx + s * 0.5f + 8, y + s * 0.5f + 8}, dark}, {{dx, y + s * 0.5f + 8}, dark}};
        for (const auto& v : q) bg.append(v);
        add(icons, ids[k], x, y, s, iconIsGlyph(ids[k]) ? sf::Color(0x3b, 0x30, 0x26) : sf::Color::White);
        add(icons, ids[k], dx + 4, y + 4, s * 0.5f, iconIsGlyph(ids[k]) ? sf::Color(0xea, 0xdf, 0xca) : sf::Color::White);
    }
    rt.draw(bg);
    sf::RenderStates st;
    st.texture = &tex_;
    rt.draw(icons, st);
    if (font) {
        for (size_t k = 0; k < ids.size(); k++) {
            sf::Text label(*font, ids[k], 14);
            label.setFillColor(sf::Color(0x3b, 0x2a, 0x17));
            label.setPosition({10.f + float(int(k) % COLS * cellW), 10.f + float(int(k) / COLS * cellH) + ICON_SIZE * scale + 4.f});
            rt.draw(label);
        }
    }
    rt.display();
    return rt.getTexture().copyToImage().saveToFile(path);
}

} // namespace ant
