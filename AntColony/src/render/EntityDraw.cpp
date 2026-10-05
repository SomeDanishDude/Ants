#include "render/EntityDraw.h"

#include "core/Color.h"
#include "render/WorldView.h"
#include "sim/Colony.h"
#include "sim/Data.h"
#include "sim/Materials.h"

namespace ant {

const char* roleViewLabel(RoleView v) {
    static const char* L[] = {"pips", "tint", "off"};
    return L[size_t(v)];
}

namespace {

void drawAnt(WorldView& r, const Ant& a, const AntSprites& sp, RoleView mode, double zoom, const std::vector<uint32_t>& lut) {
    const AntSprite& spr = sp.get(a.caste, a.dir, a.frame);
    const bool hasRole = mode != RoleView::Off;
    const Role role = roleOf(a);
    const Palette7& pal = mode == RoleView::Tint ? rolePalette(role)
                          : a.caste == Caste::Male ? sp.palMale
                          : a.callow > 0           ? sp.palCallow
                                                   : sp.pal;
    const bool flying = a.state == AntState::Fly;
    if (mode == RoleView::Pips && hasRole && role != Role::Rest && role != Role::Queen && !flying && zoom >= 2.5) {
        const uint32_t c = roleColor(role);
        r.plot(a.x, a.y - 4, c);
        r.plot(a.x + 1, a.y - 4, c);
    }
    for (const SpritePx& p : spr.px) {
        if (p.part == 5) { r.plot(a.x + p.x, a.y + p.y, pal[5]); continue; }
        if (flying && p.part == 3) continue;   // legs tucked in while flying
        r.plot(a.x + p.x, a.y + p.y, pal[p.part]);
    }
    if (a.carry) {
        const int mx = a.x + spr.mouthX, my = a.y + spr.mouthY;
        uint32_t c;
        if (a.carry == Carry::BROOD) c = 0xffe6f2f6u;
        else if (a.carry == Carry::FOOD) c = lut[size_t(lutIndex(Vis::FOOD_BASE + (a.carrySub <= 5 ? a.carrySub : 0), 2, 0, 0, 0))];
        else if (a.carry == Carry::TRASH) c = a.carryMat == M::CORPSE ? 0xff1b2129u : 0xff6a7a60u;
        else c = lut[size_t(lutIndex(visualId(a.carryMat, a.carrySub), 1, 0, 0, 0))];
        r.plot(mx, my, c);
        if (a.carry == Carry::FOOD || a.carry == Carry::BROOD) r.plot(mx + (spr.mouthX > 0 ? 1 : -1), my, c);
    }
}

bool startsWith(const std::string& s, const char* p) { return s.rfind(p, 0) == 0; }

} // namespace

void drawColony(WorldView& r, const Colony& col, const AntSprites& sprites, RoleView mode, double zoom,
                const std::vector<uint32_t>& lut) {
    const Species& sp = col.species;
    const bool myrm = startsWith(sp.latin, "Messor") || startsWith(sp.latin, "Solenopsis") || startsWith(sp.latin, "Pogonomyrmex");
    const uint32_t egg = hexU32("#f6f2e6"), larva = hexU32("#f0e5c6"), larva2 = hexU32("#ddcaa0");
    const uint32_t pupa = myrm ? hexU32("#eee6d6") : hexU32("#d6bd86"), pupa2 = myrm ? hexU32("#cfc5b0") : hexU32("#bfa36c");
    for (const auto& bp : col.brood) {
        const Brood& b = *bp;
        if (!b.alive || b.carried) continue;
        if (!r.inView(b.x, b.y)) continue;
        const bool big = b.caste != Caste::Worker;
        if (b.stage == Stage::EGG) {
            r.plot(b.x, b.y, egg);
            if (big) r.plot(b.x + 1, b.y, egg);
        } else if (b.stage == Stage::LARVA) {
            r.plot(b.x, b.y, larva);
            r.plot(b.x + 1, b.y, b.hungry ? larva2 : larva);
            if (big) r.plot(b.x - 1, b.y, larva2);
        } else {
            r.plot(b.x, b.y, pupa);
            r.plot(b.x + 1, b.y, pupa2);
            if (big) { r.plot(b.x, b.y - 1, pupa); r.plot(b.x + 1, b.y - 1, pupa); }
        }
    }
    for (const auto& ap : col.ants)
        if (ap->alive && r.inView(ap->x, ap->y, 6)) drawAnt(r, *ap, sprites, mode, zoom, lut);
}

} // namespace ant
