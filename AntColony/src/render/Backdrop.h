#pragma once
// Two parallax backdrop layers (distant trees + hills), pre-rendered into RenderTextures that reach
// below the lowest valley, re-rendered only when season / light / sky colour change (port of
// render.js renderBackdrop).
#include <array>
#include <string>

#include "core/Color.h"
#include "gfx/ProcArt.h"
#include "render/Camera.h"
#include "render/Draw2D.h"

namespace ant {

class World;
struct Biome;

class Backdrop {
public:
    void setShapes(std::array<BackdropLayer, 2> layers) { shapes_ = std::move(layers); key_.clear(); }
    void update(const World& world, const Biome& biome, int season, const std::array<int, 3>& skyBot, double light);
    // `tint` multiplies the layers (the lighting's hue at sunrise / sunset)
    void draw(sf::RenderTarget& t, const Camera& cam, double worldW, sf::Color tint = sf::Color::White) const;

private:
    std::array<BackdropLayer, 2> shapes_;
    std::array<sf::RenderTexture, 2> rt_;
    std::array<bool, 2> ok_{};
    std::string key_;
    draw::Batch batch_;
};

} // namespace ant
