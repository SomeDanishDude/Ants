#pragma once
// Nest: the colony's excavation plan (tunnels + chambers), the dig frontier and auto-expansion
// (exact port of nest.js). Chambers are referenced by id everywhere outside this class.
#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "core/Grid.h"

namespace ant {

class Rng;
class Sim;
class World;

enum class ChamberType : uint8_t { Queen, Brood, Food, Midden, Rest, Count };
struct ChamberTypeInfo { const char* key; const char* name; const char* color; };
const ChamberTypeInfo& chamberInfo(ChamberType t);
std::optional<ChamberType> chamberTypeFromKey(const std::string& key);

using Pt = std::array<double, 2>;
using Path = std::vector<Pt>;

struct Chamber {
    int id = 0;
    ChamberType type = ChamberType::Rest;
    int cx = 0, cy = 0, rx = 0, ry = 0;
    std::vector<int> cells;
    int floorY = 0;
    bool player = false;
    int food = 0, cap = 0;
};

struct Entrance {
    int x = 0, y = 0, id = 0;
    Path shaft;
    std::vector<int> plug;
};

struct SteerOpt { double wobble = 0; double r = 1.1; int free = 8; };
struct BranchOpt { const Path* from = nullptr; std::optional<double> minDepth, maxDepth; int dir = 0; };
struct ChamberOpt { bool player = false; bool shallowOk = false; };

class Nest {
public:
    explicit Nest(Sim& sim);

    // queries
    Chamber* chamberAt(int x, int y);
    Chamber* byId(int id);
    std::vector<Chamber*> ofType(ChamberType t);
    double depthAt(double x, double y) const;

    // founding + plan building
    void foundColony(Rng& rng);
    void excavateAll(const std::function<bool(int)>& filter = {});
    Entrance& addEntrance(int x);
    Path steer(double x, double y, double ang, double len, const SteerOpt& opt, Rng& rng, const Pt* target = nullptr);
    bool clearAt(double x, double y, double r, bool started) const;
    void commitPath(const Path& pts, double r, int narrowTop = 0);
    void markDisc(double cx, double cy, double r);
    void markCell(int i);
    std::vector<int> chamberCells(int cx, int cy, int rx, int ry) const;
    Chamber* tryChamber(ChamberType type, double cx, double cy, int rx, int ry, const ChamberOpt& opts = {});
    Chamber* forceChamber(ChamberType type, double cx, double cy, int rx, int ry, bool player = false);
    void removeChamber(int id);
    Chamber* autoBranch(ChamberType type, Rng& rng, const BranchOpt& opt = {});
    bool deepen(Rng& rng);
    bool newEntrance(Rng& rng);
    void autoExpand();

    // upkeep
    void update();
    void refresh();

    // player designations + storm plugging
    void designate(double cx, double cy, double r, bool on);
    void plugEntrances();
    void unplugEntrances();

    Sim& sim;
    World& world;
    Grid<uint16_t> chamberMap;
    std::vector<std::unique_ptr<Chamber>> chambers;
    std::vector<Entrance> entrances;
    Path tunnelPts;                 // sampled points along planned tunnels (anchor candidates)
    std::vector<int> planned;       // indices with the PLAN flag
    std::vector<int> frontier, workCells;
    double pct = 0;
    int totalPlan = 0, dug = 0, nextId = 1;
    bool autoPlan = true;
    int64_t lastExpand = -1;
    int maxDepth = 0;
    bool plugged = false;
    int queenChamberId = 0;

private:
    bool deepUpgrade() const;       // colony.has('deep'); M3
    std::vector<uint8_t> workSeen_; // scratch for refresh()
};

} // namespace ant
