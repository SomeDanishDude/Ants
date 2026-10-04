#pragma once
// Materials: ids, physical properties, colour palettes and the render lookup table.
// Exact port of materials.js (property tables keep the JS Float32 precision).
#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

namespace ant {

namespace M {
enum : uint8_t {
    AIR = 0, TOPSOIL = 1, LOAM = 2, SAND = 3, CLAY = 4, GRAVEL = 5, BEDROCK = 6, ROCK = 7,
    WATER = 8, LOOSE = 9, FOOD = 10, CORPSE = 11, WASTE = 12, SNOW = 13, ICE = 14, LITTER = 15, ROOT = 16,
    COUNT = 17,
    OOB = 255,   // sentinel stored in the guard band around the grid ("outside the world")
};
}

// Food sub-types (world.sub for FOOD cells)
namespace FoodT {
enum : uint8_t { SEED = 0, BERRY = 1, INSECT = 2, HONEY = 3, GRAIN = 4, WORM = 5, COUNT = 6 };
}

extern const std::array<std::string_view, M::COUNT> MAT_NAMES;
extern const std::array<std::string_view, FoodT::COUNT> FOOD_NAMES;
extern const std::array<int, FoodT::COUNT> FOOD_VALUE;

// All tables have 256 entries so any byte (including the OOB sentinel) is a safe index.
struct MatProps {
    std::array<uint8_t, 256> solid{}, granular{}, soil{}, moistHold{}, fieldCap{};
    std::array<uint16_t, 256> dig{};
    std::array<float, 256> perm{}, stab{}, erode{}, slide{};
};
extern const MatProps MP;

namespace Flag {
enum : uint8_t { PLAN = 1, REINF = 2, CHAMBER = 4, ENTRANCE = 8, PLUG = 16 };
}

// Visual ids: 0 = tunnel background, 1..16 = materials, 20+soil = loose soil, 30+food = food types
namespace Vis {
enum : int { TUNNEL = 0, LOOSE_BASE = 20, FOOD_BASE = 30, COUNT = 40 };
}

int visualId(uint8_t m, uint8_t sub);

// palette[vis] = 4 shades (dark -> light) as packed colours; empty entries have no palette.
struct Palette { bool present = false; std::array<std::array<int, 3>, 4> rgb{}; };
const std::array<Palette, Vis::COUNT>& palettes();

// [vis][shade4][moist8][rim2][depth8] -> packed colour
std::vector<uint32_t> buildColorLUT();
inline int lutIndex(int vis, int shade, int moist, int rim, int depth) {
    return ((((vis * 4 + shade) * 8 + moist) * 2 + rim) * 8) + depth;
}

} // namespace ant
