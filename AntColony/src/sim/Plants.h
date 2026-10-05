#pragma once
// Procedural pixel-art vegetation: generation, roots, seasonal raster and food drops.
// Exact port of plants.js (the raster lives in the sim because plant bounds decide where food drops).
#include <cstdint>
#include <string>
#include <vector>

namespace ant {

class Rng;
class World;
struct Biome;

enum class PlantKind : uint8_t { Grass, TallGrass, Flower, Bush, Tree, Pine, Acacia, Olive, Palm, Succulent, Cactus, Fern, Count };
const char* plantKindName(PlantKind k);
PlantKind plantKindFromName(const std::string& s, bool* ok = nullptr);

struct PlantBounds { int x0 = 0, x1 = 0, y0 = 0, y1 = 0; };

struct Plant {
    int id = 0;
    PlantKind kind = PlantKind::Grass;
    int x = 0, y = 0;
    uint32_t seed = 0;
    double size = 1, age = 0, foodAcc = 0;
    bool alive = true;
    std::string tree;     // apple / oak / birch / fig (kind == Tree)
    std::string flower;   // flower variety (kind == Flower)
    bool hasBounds = false;
    PlantBounds bounds;
};

class Plants {
public:
    explicit Plants(World& world);

    void generate(Rng& rng, const Biome& biome);
    // One plant step (every 30 ticks). drought/mast are the JS multipliers' inputs.
    void update(Rng& rng, int season, double droughtDays, double mastDays, double dtDays);
    void render(int season);                         // re-raster the flora layer
    Plant* add(Rng& rng, const std::string& kind, int x, const std::string& flower = {});
    void dropFood(Plant& p, Rng& rng);
    bool drop(Plant& p, Rng& rng, uint8_t m, uint8_t s);
    static double foodRate(PlantKind kind, int season, bool mild);

    World& world;
    std::vector<Plant> list;
    std::vector<uint32_t> flora;   // W*H packed colours, 0 = transparent
    bool dirty = true;
    int drawnSeason = -1;
    bool mildWinter = false;
    int nextId = 1;
    const Biome* biome = nullptr;

private:
    bool nearSurfaceRock(int x, int r) const;
    void growRoots(const Plant& p);
};

} // namespace ant
