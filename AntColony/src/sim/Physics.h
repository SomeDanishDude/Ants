#pragma once
// Cellular physics: falling grains, flowing water, soil moisture, seepage, erosion and cave-ins
// (port of physics.js). Only 32x32 chunks woken by a change are simulated; the moisture pass
// sweeps every 16th row per tick. Math.random() is replaced by the Sim's fast OS-seeded RNG.
#include <cstdint>
#include <vector>

#include "core/Rng.h"

namespace ant {

class Sim;
class World;

namespace io { struct SaveCodec; }

class Physics {
    friend struct io::SaveCodec;
public:
    explicit Physics(Sim& sim);
    void step() { stepCells(); moisturePass(); }
    void stepCells();      // falling grains and flowing water in the woken chunks
    void moisturePass();   // every 16th soil row: drainage, seepage, evaporation, cave-ins

    Sim& sim;
    World& world;
    int64_t tickN = 0;
    int collapses = 0;          // running count (for alerts)
    int recentCollapses = 0;
    double collapseMul = 1;
    double seasonalWT = 0;      // spring thaw raises the water table (set by Sim every 600 ticks)

private:
    void move(int i, int j);
    void grain(int i, int x, int y);
    bool absorb(int i, int j);
    void water(int i, int x, int y);
    void erodeAround(int x, int y);
    // what one row of the moisture pass changed outside the cells themselves (applied in row order)
    struct RowOut { std::vector<int> wakes, collapses; uint64_t version = 0; };
    void collapseRow(int i, uint8_t m, RowOut& out);
    static FastRng rowRng(uint64_t passSeed, int row);
    double rnd();

    std::vector<uint8_t> run_;
    std::vector<int> rows_;           // the moisture pass's rows this tick
    std::vector<RowOut> rowOut_;
    uint8_t sv_ = 1;
    double evapWater_ = 0;
};

} // namespace ant
