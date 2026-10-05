#include "render/Clouds.h"

#include <algorithm>
#include <cstring>

#include "core/JsMath.h"

namespace ant {

bool Clouds::build(const CloudSet& set) {
    const unsigned W = CELL_W * 16, H = CELL_H * 3;
    std::vector<uint32_t> px(size_t(W) * H, 0);
    for (int tone = 0; tone < 3; tone++) {
        const auto& sprites = set.tones[size_t(tone)];
        for (size_t s = 0; s < sprites.size() && s < 16; s++) {
            const CloudSprite& sp = sprites[s];
            const int ox = int(s) * CELL_W, oy = tone * CELL_H;
            for (int y = 0; y < sp.h && y < CELL_H; y++)
                std::memcpy(&px[size_t(oy + y) * W + size_t(ox)], &sp.px[size_t(y) * sp.w], size_t(std::min(sp.w, CELL_W)) * 4);
            rects_[size_t(tone)][s] = sf::IntRect({ox, oy}, {sp.w, sp.h});
        }
    }
    ok_ = atlas_.resize({W, H});
    if (ok_) {
        atlas_.update(reinterpret_cast<const std::uint8_t*>(px.data()));
        atlas_.setSmooth(false);
    }
    return ok_;
}

void Clouds::draw(sf::RenderTarget& t, const Camera& cam, const std::vector<Cloud>& list,
                  double cloud, double daylight, double horizon, sf::Color light) {
    if (!ok_ || list.empty()) return;
    const int tone = cloud > 0.85 ? 2 : cloud > 0.55 ? 1 : 0;
    const double z = cam.zoom, left = cam.left(), top = cam.top(), cw = cam.screenW;
    const sf::Color tint(light.r, light.g, light.b, uint8_t(js::round(255 * (0.25 + 0.75 * (0.35 + 0.65 * daylight)))));
    sf::VertexArray va(sf::PrimitiveType::Triangles);
    for (const Cloud& c : list) {
        const sf::IntRect r = rects_[size_t(tone)][size_t(c.sprite & 15)];
        const double wx = c.x + (cam.x - c.x) * 0.15;
        const double w = r.size.x * c.scale * z, h = r.size.y * c.scale * z;
        const double x = (wx - left) * z - w / 2, y = (c.y - top) * z;
        if (x > cw || x + w < 0 || y > horizon) continue;
        const float x0 = float(js::round(x)), y0 = float(js::round(y));
        const float x1 = x0 + float(js::round(w)), y1 = y0 + float(js::round(h));
        const float u0 = float(r.position.x), v0 = float(r.position.y), u1 = u0 + r.size.x, v1 = v0 + r.size.y;
        const sf::Vertex a{{x0, y0}, tint, {u0, v0}}, b{{x1, y0}, tint, {u1, v0}}, cc{{x1, y1}, tint, {u1, v1}}, d{{x0, y1}, tint, {u0, v1}};
        va.append(a); va.append(b); va.append(cc);
        va.append(a); va.append(cc); va.append(d);
    }
    sf::RenderStates st;
    st.texture = &atlas_;
    t.draw(va, st);
}

} // namespace ant
