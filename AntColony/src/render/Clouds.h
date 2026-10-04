#pragma once
// Pixel clouds: the 3 tones x 16 procedural sprites live in one atlas texture; each cloud in the sky
// is a textured quad (nearest filtering) with slow parallax.
#include <array>
#include <vector>

#include "gfx/ProcArt.h"
#include "render/Camera.h"
#include "render/Sfml.h"

namespace ant {

struct CloudInstance { double x = 0, y = 0; int sprite = 0; double scale = 1, speed = 1; };

class Clouds {
public:
    bool build(const CloudSet& set);
    void draw(sf::RenderTarget& t, const Camera& cam, const std::vector<CloudInstance>& list,
              double cloud, double daylight, double horizon);

private:
    static constexpr int CELL_W = 64, CELL_H = 32;   // sprites are at most 60 x 27
    sf::Texture atlas_;
    std::array<std::array<sf::IntRect, 16>, 3> rects_{};
    bool ok_ = false;
};

} // namespace ant
