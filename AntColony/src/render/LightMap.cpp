#include "render/LightMap.h"

#include <cstring>

namespace ant {

void LightMap::update(const World& world, const Nest* nest) {
    if (!field_.update(world, nest)) return;
    const int W = field_.width(), H = field_.height();
    LightField::Rect r = field_.takeDirty();
    if (tex_.getSize() != sf::Vector2u(unsigned(W), unsigned(H))) {
        ok_ = tex_.resize({unsigned(W), unsigned(H)});
        if (!ok_) return;
        tex_.setSmooth(false);
        r = {0, 0, W - 1, H - 1};
    }
    if (!ok_ || r.empty()) return;
    const int rw = r.x1 - r.x0 + 1, rh = r.y1 - r.y0 + 1;
    const std::vector<uint32_t>& meta = field_.meta();
    upload_.resize(size_t(rw) * size_t(rh));
    for (int y = 0; y < rh; y++)
        std::memcpy(upload_.data() + size_t(y) * size_t(rw), meta.data() + size_t(r.y0 + y) * size_t(W) + size_t(r.x0), size_t(rw) * 4);
    tex_.update(reinterpret_cast<const std::uint8_t*>(upload_.data()), {unsigned(rw), unsigned(rh)}, {unsigned(r.x0), unsigned(r.y0)});
}

} // namespace ant
