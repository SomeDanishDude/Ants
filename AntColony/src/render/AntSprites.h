#pragma once
// Ant sprites (port of ants.js buildAntSprites): body shapes in template space rasterised for
// 16 headings x 2 leg frames per caste, plus species palettes and the role colour palettes.
// Pixel parts: 0 head, 1 thorax, 2 gaster, 3 legs, 4 gaster gloss, 5 wings, 6 head gloss.
#include <array>
#include <cstdint>
#include <vector>

#include "sim/Ant.h"

namespace ant {

struct Species;

struct SpritePx { int8_t x, y; uint8_t part; };
struct AntSprite { std::vector<SpritePx> px; int mouthX = 0, mouthY = 0; };
using Palette7 = std::array<uint32_t, 7>;

struct AntSprites {
    // [caste][heading 0..15][leg frame 0..1]
    std::array<std::array<std::array<AntSprite, 2>, 16>, size_t(Caste::Count)> sprites;
    Palette7 pal{}, palCallow{}, palMale{};
    const AntSprite& get(Caste c, int dir, int frame) const { return sprites[size_t(c)][size_t(dir & 15)][size_t(frame & 1)]; }
};

AntSprites buildAntSprites(const Species& species);
const Palette7& rolePalette(Role r);   // the "tint" view
uint32_t roleColor(Role r);            // pips / legend

} // namespace ant
