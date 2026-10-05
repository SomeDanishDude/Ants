#pragma once
// Ants and brood plotted into the pixel world buffer (port of colony.draw / AS.drawAnt).
#include <cstdint>
#include <vector>

#include "render/AntSprites.h"

namespace ant {

class Colony;
class WorldView;

enum class RoleView : uint8_t { Pips, Tint, Off };   // R cycles pips -> tint -> off
const char* roleViewLabel(RoleView v);

void drawColony(WorldView& view, const Colony& col, const AntSprites& sprites, RoleView mode, double zoom,
                const std::vector<uint32_t>& lut);

} // namespace ant
