#pragma once
// Everything the player can do to the simulation (the manager tools and settings). The UI only
// changes the sim through these; there are no god commands.
#include <string>

#include "sim/Colony.h"
#include "sim/Nest.h"

namespace ant {

class Sim;

namespace cmd {

constexpr int BRUSH_MIN = 1, BRUSH_MAX = 14;
// Chamber sizes S / M / L as half-widths and half-heights in cells.
constexpr int CHAMBER_SIZES[3][2] = {{7, 4}, {10, 5}, {14, 7}};

double planRadius(int brush);                                     // the Dig tunnel brush is narrower than the eraser
void planTunnel(Sim& sim, double wx, double wy, int brush);       // paint tunnels for the workers to dig
void cancelPlan(Sim& sim, double wx, double wy, int brush);       // remove planned tunnels / player chambers
const Chamber* placeChamber(Sim& sim, ChamberType type, double wx, double wy, int size);   // null if not allowed
bool buyUpgrade(Sim& sim, Up id);
void setAutoPlan(Sim& sim, bool on);
void expandNow(Sim& sim);
void setEntrancesPlugged(Sim& sim, bool plugged);
void setRandomEvents(Sim& sim, bool on);
bool randomEvents(const Sim& sim);

} // namespace cmd
} // namespace ant
