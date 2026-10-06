#pragma once
// G2: the light that reaches underground, per world cell (CPU side of render/LightMap; no SFML,
// so the tests can check it). One packed RGBA value per cell:
//   R  daylight leaking in through the openings to the sky (fades along the tunnels; the shader
//      colours it with the light of the hour)
//   G  the warm glow of the queen's chamber and the nurseries
//   B  occlusion: how enclosed a dug cell is (ambient occlusion)
// Light travels through open dug space (air, water, food in tunnels; water like air, so the map
// needn't follow flowing water) and two cells into the walls.
// Kept up to date incrementally: after the world changed, the cells are classified (solid / open
// dug space / open air) 16 at a time, a quarter of the world per update. When no cell changed
// class, nothing else happens; otherwise the occlusion is updated around the changed cells, the
// light is spread again, and the area whose values changed is reported.
#include <cstdint>
#include <vector>

namespace ant {

class World;
class Nest;

class LightField {
public:
    // Brings the field up to date; true if any value changed (see takeDirty).
    bool update(const World& world, const Nest* nest);
    void reset() { fresh_ = true; }   // a new world: rebuild everything on the next update
    const std::vector<uint32_t>& meta() const { return meta_; }
    int width() const { return W_; }
    int height() const { return H_; }
    struct Rect {
        int x0, y0, x1, y1;   // inclusive
        bool empty() const { return x1 < x0; }
    };
    Rect takeDirty();                 // the area changed since the last call
    // The cells that changed class in the last update (G4 uses them for digging dust), with their
    // previous class: 0 solid, 1 open dug space, 2 open air; classAt() gives the new one.
    struct Change { int i; uint8_t was; };
    const std::vector<Change>& changes() const { return changes_; }
    uint8_t classAt(int i) const { return state_[size_t(i)]; }

private:
    struct Source { int i; int d; };       // seed cell and starting distance
    void rebuildAll(const World& world);
    bool classify(const World& world, int part, int parts);   // true if a cell changed class
    void updateOcclusion();
    void rebuildLight(const Nest* nest);
    // Dijkstra from the seeds through open dug space, then up to two cells into the walls; writes
    // the light (exp(-distance / len)) into the channel at `shift` of meta_
    void spread(std::vector<Source>& seeds, double len, int maxCells, int shift);
    void dirty(int i);

    int W_ = 0, H_ = 0;
    std::vector<uint8_t> state_;           // 0 solid, 1 open dug space, 2 open air (sky, puddles)
    std::vector<uint8_t> closed_;          // solid cells in the 5x5 around each cell
    std::vector<uint32_t> meta_;
    std::vector<Change> changes_;
    // light
    std::vector<int> lit_, prevLit_;       // cells with daylight or glow
    std::vector<uint16_t> oldLight_;       // their previous R+G, to report only what changed
    std::vector<uint8_t> wasLit_;
    std::vector<uint16_t> dist_;
    std::vector<uint8_t> level_;           // 0 dug space, 1-2 wall ring (light stops after ring 2)
    std::vector<int> distTouched_, sky_;
    std::vector<std::vector<int>> buckets_;
    std::vector<Source> seeds_;
    int dx0_ = 0, dy0_ = 0, dx1_ = -1, dy1_ = -1;   // changed area
    bool fresh_ = true;
    uint64_t version_ = 0, chamberKey_ = 0;
    int part_ = 0, pending_ = 0;           // classify: next part, parts left in this sweep
};

} // namespace ant
