#pragma once
// G3: glow and bloom. Whatever shines (the sun and moon, the lightning bolt, the queen's crown, the
// soul wisps, glints on water and wet ground, the warm chamber light) is drawn into a quarter-size
// emissive image, with everything that hides it (clouds, the parallax layers, the soil) drawn black.
// That image is blurred over several levels (dual-filter downsampling, then upsampling with each
// level added back: a tight glow plus a wide soft one) and added onto the scene before the UI.
// Needs shaders; without them there is simply no bloom.
#include <array>

#include "render/Sfml.h"

namespace ant {

class Bloom {
public:
    bool init();                     // compiles the shaders (logs the outcome)
    bool ok() const { return ok_; }
    // The emissive target for a frame of size w x h, cleared to black, with a view in full-size
    // coordinates (draw into it as into the scene). False if it can't be used.
    bool begin(unsigned w, unsigned h);
    sf::RenderTexture& emissive() { return levels_[0]; }
    // Blurs the emissive image and adds it onto `out` (full size).
    void apply(sf::RenderTarget& out, float strength);

private:
    static constexpr unsigned SCALE = 4;      // the emissive image is a quarter of the frame (each way)
    static constexpr int LEVELS = 5;          // 1/4 .. 1/64 of the frame
    std::array<sf::RenderTexture, LEVELS> levels_;   // downsampled
    std::array<sf::RenderTexture, LEVELS> ups_;      // upsampled (ups_[k] has the size of levels_[k])
    sf::Shader down_, up_, composite_;
    sf::Vector2u size_{0, 0};
    bool ok_ = false, sized_ = false;
};

} // namespace ant
