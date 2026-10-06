#pragma once
// Sky gradient, twinkling stars and the pixel sun/moon with radial glows (port of render.js).
#include <vector>

#include "core/Color.h"
#include "gfx/ProcArt.h"
#include "render/Draw2D.h"

namespace ant {

struct SkyColors { Rgb top, bot; };
SkyColors skyAt(double hour);   // keyframed colours over the day

class Sky {
public:
    void setStars(std::vector<Star> stars) { stars_ = std::move(stars); }
    // Gradient between screen rows y0 (top colour) and y1 (bottom colour), clamped outside.
    void drawGradient(sf::RenderTarget& t, float y0, float y1, const Rgb& top, const Rgb& bot);
    // Stars sit between the top of the world and `surfBase`; skipped near the horizon.
    void drawStars(sf::RenderTarget& t, double zoom, double surfBase, double worldTopY, double horizon,
                   double daylight, double cloud, double timeSec);
    // `emissive`: for the bloom's emissive image (render/Bloom): the bright discs only, no glow
    void drawSunMoon(sf::RenderTarget& t, double hour, double horizon, double zoom, double cloud, bool emissive = false);

private:
    std::vector<Star> stars_;
    draw::Batch batch_;
};

} // namespace ant
