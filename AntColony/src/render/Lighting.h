#pragma once
// The world's lighting: a GLSL 1.20 fragment shader applied while the world image is drawn.
//  G1 outdoors: cells above the ground line are lit by the light of the hour (warm at sunrise and
//     sunset, cool moonlight at night, grey and dim under rain clouds) and by lightning near the bolt.
//  G2 underground: the light falls with depth and in enclosed tunnels; daylight leaks in through
//     the openings and the queen's chamber and nurseries glow warm (render/LightMap); ants, brood
//     and creatures keep a minimum brightness.
//  G3 a second shader draws the world into the bloom's emissive image (render/Bloom): glints on
//     water and wet ground, the warm chamber light, and black for everything that hides a glow.
//  G4 water shimmers, darkens with depth and reflects the sky where it is open to it.
// Where shaders are unavailable (or --no-shaders) the web version's CPU night tint is used instead
// (WorldView), so the game still looks as before.
#include "render/Sfml.h"

namespace ant {

class LightMap;
class Weather;
class World;
class WorldView;

struct LightParams {
    sf::Glsl::Vec3 mult{1, 1, 1};   // multiplies outdoor colours
    sf::Glsl::Vec3 lift{0, 0, 0};   // added afterwards, 0..1 (sky glow: keeps nights readable)
    float sat = 1;                  // colour saturation (overcast light is flatter)
    sf::Glsl::Vec3 flash{0, 0, 0};  // lightning light at the bolt, 0..1 per channel
    double flashX = 0;              // bolt position, world cells
    float flashRadius = 110;        // cells
    // no shader needed: vertex colours for the parallax layers (the light's hue only: they have
    // their own day/night shading) and for the clouds (lit like the outdoors, never below a third)
    sf::Color backdrop = sf::Color::White;
    sf::Color clouds = sf::Color::White;
    double skyDim = 1;              // storms darken the sky gradient and the backdrop's light too
    sf::Glsl::Vec3 sky{1, 1, 1};    // G2: the outdoor light, as it leaks in through the openings
    sf::Glsl::Vec3 skyColor{0.7f, 0.8f, 0.9f};   // G4: the sky at the horizon, which open water reflects
};

class Lighting {
public:
    bool init();                    // compiles the shader (logs the outcome); false = use the fallback
    bool ok() const { return ok_; }

    // flash: the lightning flash level (0..1, WeatherFx), flashX its bolt in world cells
    static LightParams compute(double hour, double daylight, const Weather& weather, double flash, double flashX);
    // The shader with its uniforms set for drawing `view` (the sprite binds the world texture);
    // null if it can't be used (then draw without it).
    // `time` in seconds moves the water.
    const sf::Shader* prepare(const WorldView& view, const LightMap& map, const World& world, const LightParams& p, double time);
    // The underground ambient light at a depth below the ground line (what the shader uses; for particles).
    static double underground(double depthCells);
    // G3: the shader that draws the world into the bloom's emissive image (glints, chamber light;
    // everything else black). `time` in seconds drives the twinkling.
    bool emissiveOk() const { return emitOk_; }
    const sf::Shader* prepareEmissive(const WorldView& view, const LightMap& map, const World& world, const LightParams& p,
                                      double time);

private:
    sf::Shader shader_, emit_;
    bool ok_ = false, emitOk_ = false;
};

} // namespace ant
