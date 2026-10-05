#pragma once
// Weather drawn over the world (port of render.js drawWeatherFx): rain streaks / snowflakes that
// stop on the ground (and splash), the lightning bolt, the white flash and ground fog.
// Purely visual, so it uses its own RNG and real frame time (it keeps falling while paused).
#include <vector>

#include "core/Rng.h"
#include "render/Camera.h"
#include "render/Draw2D.h"

namespace ant {

class World;
class Weather;
class WorldView;
class Effects;

class WeatherFx {
public:
    WeatherFx() : rng_(cryptoState()) {}
    void draw(sf::RenderTarget& t, const Camera& cam, const WorldView& view, const World& world,
              const Weather& weather, double realDt, double light, Effects& effects);
    void clear() { precip_.clear(); flash_ = 0; }

private:
    struct Drop { double x, y, s; };
    std::vector<Drop> precip_;
    double flash_ = 0;
    FastRng rng_;
    draw::Batch batch_;
};

} // namespace ant
