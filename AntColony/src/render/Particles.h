#pragma once
// G4: small visual particles in the world, moved in real time (they keep going while the game is
// paused, like the rain): splash droplets where rain lands, dust where ants dig and where soil
// caves in, leaves drifting down (by season and wind), and sparks where lightning strikes (these
// shine in the bloom). They settle on the ground, take the light of where they are, and are purely
// visual (their own random numbers; the simulation never sees them).
#include <cstdint>
#include <vector>

#include "core/Rng.h"
#include "render/Camera.h"
#include "render/Draw2D.h"

namespace ant {

class World;
struct LightParams;

class Particles {
public:
    Particles() : rng_(cryptoState()) {}
    void clear() { list_.clear(); }

    void splash(double x, double y, bool onWater);              // rain landing (world cells)
    void dust(double x, double y, uint32_t color, int n);        // packed 0xAABBGGRR
    void sparks(double x, double y, int n);
    // Leaves drifting into the visible sky from the trees above (none in winter; most in autumn).
    void ambientLeaves(const Camera& cam, const World& world, int season, double wind, double dt);

    void update(const World& world, double wind, double dt);   // wind: signed strength (Weather wind * dir)
    // `lp` (when lit): outdoor particles take the light of the hour, underground ones darken with depth.
    void draw(sf::RenderTarget& t, const Camera& cam, const World& world, const LightParams* lp);
    void drawEmissive(sf::RenderTarget& t, const Camera& cam);  // the sparks, for the bloom
    size_t count() const { return list_.size(); }

private:
    enum class Kind : uint8_t { Drop, Dust, Leaf, Spark };
    struct P {
        float x, y, vx, vy;    // cells, cells per second
        float life, maxLife;   // seconds
        float size;            // cells
        float phase;           // leaves: flutter
        uint32_t color;
        Kind kind;
        bool resting;          // settled on the ground (fades where it lies)
    };
    static constexpr size_t MAX = 4000;
    void add(const P& p) { if (list_.size() < MAX) list_.push_back(p); }
    std::vector<P> list_;
    FastRng rng_;
    double leafCarry_ = 0;
    draw::Batch batch_;
};

} // namespace ant
