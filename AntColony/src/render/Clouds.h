#pragma once
// Pixel clouds: the 3 tones x 16 procedural sprites live in one atlas texture; each cloud in the sky
// is a textured quad (nearest filtering) with slow parallax.
#include <array>
#include <vector>

#include "gfx/ProcArt.h"
#include "render/Camera.h"
#include "render/Sfml.h"
#include "sim/Weather.h"

namespace ant {

class Clouds {
public:
    bool build(const CloudSet& set);
    void draw(sf::RenderTarget& t, const Camera& cam, const std::vector<Cloud>& list,
              double cloud, double daylight, double horizon, sf::Color light = sf::Color::White);   // light: rgb of the lighting

private:
    static constexpr int CELL_W = 64, CELL_H = 32;   // sprites are at most 60 x 27
    sf::Texture atlas_;
    std::array<std::array<sf::IntRect, 16>, 3> rects_{};
    bool ok_ = false;
};

} // namespace ant
