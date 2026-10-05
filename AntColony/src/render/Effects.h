#pragma once
// Short-lived world effects, aged per frame (port of render.js drawEffects): rain splashes,
// highlight rings and the pale "soul" wisp rising where an ant died.
#include <vector>

#include "render/Camera.h"
#include "render/Draw2D.h"

namespace ant {

struct Effect {
    enum class Kind : uint8_t { Splash, Ring, Soul } kind = Kind::Splash;
    double x = 0, y = 0;
    int t = 0, T = 0;
    double r0 = 4;
    uint32_t color = 0;   // 0xAABBGGRR, 0 = the kind's default
};

class Effects {
public:
    void add(const Effect& e) { list_.push_back(e); }
    void clear() { list_.clear(); }
    void draw(sf::RenderTarget& t, const Camera& cam);   // ages the effects
    // G3: the soul wisps into the bloom's emissive image (after draw)
    void drawEmissive(sf::RenderTarget& t, const Camera& cam);

private:
    std::vector<Effect> list_;
    draw::Batch fill_, rings_;
};

} // namespace ant
