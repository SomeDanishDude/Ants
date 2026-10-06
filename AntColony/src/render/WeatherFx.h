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
class Particles;

class WeatherFx {
public:
    WeatherFx() : rng_(cryptoState()) {}
    // Before the world is drawn: a fresh bolt sets the flash (the lighting shader lights the world with it).
    void preFrame(const Weather& weather);
    double flash() const { return flash_; }
    double flashX() const { return flashX_; }
    // `flashOverlay` scales the white full-screen flash (less of it when the world itself is lit);
    // with `bloom` the bolt gets its glow from the bloom instead of wide halo strokes; with `particles`
    // (G4) landing rain throws droplets and the snowflakes come in different sizes
    void draw(sf::RenderTarget& t, const Camera& cam, const WorldView& view, const World& world,
              const Weather& weather, double realDt, double light, Effects& effects, double flashOverlay = 1, bool bloom = false,
              Particles* particles = nullptr);
    // G3: the bolt into the bloom's emissive image
    void drawEmissive(sf::RenderTarget& t, const Camera& cam, const Weather& weather);
    void clear() { precip_.clear(); flash_ = 0; }

private:
    struct Drop { double x, y, s; };
    std::vector<Drop> precip_;
    double flash_ = 0, flashX_ = 0;
    FastRng rng_;
    draw::Batch batch_;
};

} // namespace ant
