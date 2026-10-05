#include "sim/Commands.h"

#include <algorithm>
#include <cmath>

#include "sim/Events.h"
#include "sim/Sim.h"

namespace ant::cmd {

double planRadius(int brush) { return std::max(1.2, brush * 0.6); }

void planTunnel(Sim& sim, double wx, double wy, int brush) { sim.nest->designate(wx, wy, planRadius(brush), true); }

void cancelPlan(Sim& sim, double wx, double wy, int brush) { sim.nest->designate(wx, wy, brush, false); }

const Chamber* placeChamber(Sim& sim, ChamberType type, double wx, double wy, int size) {
    const int* s = CHAMBER_SIZES[std::clamp(size, 0, 2)];
    ChamberOpt o;
    o.player = true;
    o.shallowOk = true;
    return sim.nest->tryChamber(type, std::floor(wx), std::floor(wy), s[0], s[1], o);
}

bool buyUpgrade(Sim& sim, Up id) { return sim.colony && sim.colony->buy(id); }

void setAutoPlan(Sim& sim, bool on) { sim.nest->autoPlan = on; }

// The web version's "Expand now": pretend the plan is finished and let the colony plan its next step.
void expandNow(Sim& sim) {
    Nest& n = *sim.nest;
    n.lastExpand = -1;
    n.pct = 1;
    n.autoExpand();
}

void setEntrancesPlugged(Sim& sim, bool plugged) {
    if (plugged) sim.nest->plugEntrances();
    else sim.nest->unplugEntrances();
}

void setRandomEvents(Sim& sim, bool on) { if (sim.events) sim.events->enabled = on; }
bool randomEvents(const Sim& sim) { return sim.events && sim.events->enabled; }

} // namespace ant::cmd
