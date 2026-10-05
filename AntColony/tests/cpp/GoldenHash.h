#pragma once
// FNV-1a fingerprints of sim state, field for field in the same order as tests/js/golden.js.
#include <string>
#include <vector>

#include "Test.h"
#include "core/Hash.h"
#include "sim/Colony.h"
#include "sim/Nest.h"
#include "sim/Plants.h"
#include "sim/World.h"

namespace golden {

using ant::Fnv1a;

template <class F> std::string one(F&& fn) { Fnv1a h; fn(h); return test::hex8(h.value()); }

template <class T> void hashGrid(Fnv1a& h, const ant::Grid<T>& g) { h.bytes(g.data(), g.bytes()); }

inline void hashWorldArrays(Fnv1a& h, const ant::World& w) {
    hashGrid(h, w.mat); hashGrid(h, w.sub); hashGrid(h, w.moist); hashGrid(h, w.shade);
    hashGrid(h, w.bg); hashGrid(h, w.flags);
    h.bytes(w.surf.data(), w.surf.size() * sizeof(int16_t));
    h.f64(w.waterTable); h.f64(w.surfBase); h.f64(w.minSurf);
    for (double x : w.surfaceRocks) h.f64(x);
}

inline void hashPlants(Fnv1a& h, const std::vector<ant::Plant>& list) {
    for (const auto& p : list) {
        h.f64(p.id); h.str(ant::plantKindName(p.kind)); h.f64(p.x); h.f64(p.y); h.f64(p.seed); h.f64(p.size); h.f64(p.age);
        h.u8(p.alive ? 1 : 0); h.f64(p.foodAcc); h.str(p.tree); h.str(p.flower);
    }
}

inline void hashNest(Fnv1a& h, const ant::Nest& nest) {
    for (const auto& c : nest.chambers) {
        h.f64(c->id); h.str(ant::chamberInfo(c->type).key); h.f64(c->cx); h.f64(c->cy); h.f64(c->rx); h.f64(c->ry);
        for (int i : c->cells) h.f64(i);
    }
    for (const auto& e : nest.entrances) { h.f64(e.x); h.f64(e.y); }
    for (int i : nest.planned) h.f64(i);
    for (const auto& p : nest.tunnelPts) { h.f64(p[0]); h.f64(p[1]); }
    h.f64(nest.pct); h.f64(double(nest.frontier.size()));
}

inline void hashColony(Fnv1a& h, const ant::Colony& col) {
    for (const auto& ap : col.ants) {
        const ant::Ant& a = *ap;
        h.f64(a.id); h.str(ant::casteKey(a.caste)); h.f64(a.x); h.f64(a.y); h.f64(a.hx); h.f64(a.dir); h.f64(a.age); h.f64(a.life);
        h.f64(a.maxHp); h.f64(a.speed); h.str(ant::taskKey(a.task)); h.f64(a.moveAcc); h.f64(a.wdir);
    }
    for (const auto& bp : col.brood) {
        const ant::Brood& b = *bp;
        h.f64(b.id); h.f64(b.stage); h.str(ant::casteKey(b.caste)); h.f64(b.x); h.f64(b.y); h.f64(b.age); h.f64(b.meals); h.f64(b.cell);
    }
    h.f64(col.queen ? col.queen->id : 0); h.f64(col.foodUnits);
}

} // namespace golden
