#pragma once
// The pixel world: the visible window of cells is built on the CPU into one RGBA buffer (exact port
// of render.js buildView: LUT colours, water shimmer, plan/moisture/trail overlays), entities are
// plotted into it, and the buffer is uploaded into one persistent texture drawn with nearest
// filtering over the sky. Outdoor light comes from the lighting shader (render/Lighting), which reads
// the ground line per view column from a small texture; without shaders the web version's CPU night
// tint is applied above the ground line instead.
#include <cstdint>
#include <vector>

#include "core/JsMath.h"
#include "render/Camera.h"
#include "render/Sfml.h"

namespace ant {

class World;

class WorldView {
public:
    WorldView();

    struct Show { bool plan = false, moisture = false, pher = false; };
    Show show;

    // 1) terrain + flora into the buffer for the camera's visible area
    void begin(const World& world, const std::vector<uint32_t>& flora, const Camera& cam, int64_t tick);
    // 2) entities: plot()/inView() in world cells
    void plot(int x, int y, uint32_t c) {
        x -= x0; y -= y0;
        if (x >= 0 && y >= 0 && x < vw && y < vh) buf[size_t(y) * vw + x] = c & entityMask;
    }
    // With the lighting shader, entity pixels are tagged with alpha 254 (it draws them opaque and
    // keeps them readable underground); all ones without it.
    uint32_t entityMask = 0xffffffffu;
    // With the lighting shader, begin() tags cells for it in the alpha channel: water (251), its
    // surface (253) and wet ground open to the sky (252, glints in the bloom). The shaders draw all
    // tagged pixels opaque; without shaders nothing is tagged.
    bool tags = false;
    static constexpr uint32_t TAG_WATER = 0xfb000000u, TAG_WET = 0xfc000000u, TAG_SURFACE = 0xfd000000u;
    // like the web version's plot(): fractional coordinates are truncated toward zero (x | 0)
    void plotf(double x, double y, uint32_t c) { plot(js::toInt32(x), js::toInt32(y), c); }
    bool inView(double x, double y, double pad = 4) const {
        return x >= x0 - pad && y >= y0 - pad && x < x0 + vw + pad && y < y0 + vh + pad;
    }
    // 3) upload; `cpuTint` (no lighting shader) first applies the night tint above the ground line
    void end(const World& world, double daylight, double cloud, bool cpuTint);
    // Draws the uploaded buffer scaled by the camera zoom (nearest filtering), optionally lit.
    void draw(sf::RenderTarget& t, const Camera& cam, const sf::Shader* shader = nullptr) const;
    // per view column: the ground line in view rows (see Lighting); valid after end() without cpuTint
    const sf::Texture& groundTexture() const { return ground_; }

    const std::vector<uint32_t>& lut() const { return lut_; }

    int x0 = 0, y0 = 0, vw = 0, vh = 0;
    std::vector<uint32_t> buf;   // packed 0xAABBGGRR, 0 = transparent (sky shows through)

private:
    void nightTint(const World& world, double dark);
    void buildGround(const World& world);
    std::vector<uint32_t> lut_;
    sf::Texture tex_;
    bool texOk_ = false;
    std::vector<uint32_t> groundBuf_;
    sf::Texture ground_;
};

} // namespace ant
