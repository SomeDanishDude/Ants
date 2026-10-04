#pragma once
// Procedurally generated art data used by the renderer (pure CPU, no graphics API):
// cloud sprites, parallax backdrop layout and the star field. Exact ports of render.js so a
// world looks the same as in the web version.
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace ant {

class Rng;

struct CloudSprite { int w = 0, h = 0; std::vector<uint32_t> px; };   // packed colours, 0 = transparent
struct CloudSet { std::array<std::vector<CloudSprite>, 3> tones; };    // light, grey, dark x 16 shapes

struct BackdropItem { double x = 0; std::string kind; double h = 0, r = 0; int puffs = 1; double off = 0; };
struct BackdropLayer { std::vector<BackdropItem> items; std::vector<std::array<double, 2>> hills; double p = 0.5; };

struct Star { double x, y, phase, size; };

// Generated in this order from Rng(seed + ":render"), exactly like the web renderer.
struct RenderArt {
    CloudSet clouds;
    std::array<BackdropLayer, 2> backdrop;
    std::vector<Star> stars;
};
RenderArt makeRenderArt(const std::string& seed, int worldW, double surfBase, const std::string& backdropStyle);

CloudSet makeClouds(Rng& rng);
std::array<BackdropLayer, 2> makeBackdropShapes(Rng& rng, int W, double base, const std::string& style);
std::vector<Star> makeStars(Rng& rng);

} // namespace ant
