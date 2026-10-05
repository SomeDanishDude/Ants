#pragma once
// World grid storage (exact port of world.js) + terrain generation entry point.
#include <cstdint>
#include <vector>

#include "core/Grid.h"
#include "sim/Materials.h"

namespace ant {

class Rng;
struct Biome;

struct SoilLayer { uint8_t mat; std::vector<int16_t> top; };

class World {
public:
    World(int W, int H);

    const int W, H, N;
    Grid<uint8_t> mat, sub, moist, shade, bg, flags, stamp;
    Grid<float> pher;
    std::vector<int16_t> surf;          // original ground line
    static constexpr int CS = 32;
    const int CW, CH;
    std::vector<uint8_t> chunk;         // physics wake timers per 32x32 chunk
    double waterTable;
    double surfBase = 0;
    int minSurf = 0;
    std::vector<double> surfaceRocks;
    std::vector<int16_t> bedTop;
    std::vector<SoilLayer> layers;
    uint64_t version = 0;

    int idx(int x, int y) const { return y * W + x; }
    bool inb(int x, int y) const { return x >= 0 && y >= 0 && x < W && y < H; }
    void wake(int x, int y);
    void wakeI(int i) { wake(i % W, i / W); }
    void set(int i, uint8_t m, uint8_t s = 0) { mat[i] = m; sub[i] = s; wakeI(i); version++; }
    int colTop(int x) const;       // first non-air cell from the top of a column
    int groundAir(int x) const;    // first open-air cell at/above the original ground line
    bool isSolid(int x, int y) const { return !inb(x, y) || MP.solid[mat[y * W + x]] == 1; }
    int surfAt(int x) const { return surf[size_t(x < 0 ? 0 : (x >= W ? W - 1 : x))]; }
    bool guardsIntact() const;
};

void generateTerrain(World& world, Rng& rng, const Biome& biome);

} // namespace ant
