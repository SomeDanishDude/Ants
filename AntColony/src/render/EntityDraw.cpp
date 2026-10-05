#include "render/EntityDraw.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "core/Color.h"
#include "core/JsMath.h"
#include "render/WorldView.h"
#include "sim/Colony.h"
#include "sim/Creatures.h"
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

// ---- creatures (port of the creatures.js draw functions) ------------------------------------

void line(WorldView& r, double x0, double y0, double x1, double y1, uint32_t col) {
    const double n = std::max({std::fabs(x1 - x0), std::fabs(y1 - y0), 1.0});
    for (int s = 0; s <= n; s++) r.plotf(js::round(x0 + (x1 - x0) * s / n), js::round(y0 + (y1 - y0) * s / n), col);
}

void blob(WorldView& r, double cx, double cy, double rx, double ry, uint32_t base, uint32_t hi, uint32_t dark) {
    for (int y = int(std::floor(-ry)); y <= std::ceil(ry); y++) {
        for (int x = int(std::floor(-rx)); x <= std::ceil(rx); x++) {
            const double d = (x / rx) * (x / rx) + (y / ry) * (y / ry);
            if (d > 1) continue;
            const uint32_t col = (y < -ry * 0.35 && x < rx * 0.2) ? hi : d > 0.7 && y > 0 ? dark : base;
            r.plotf(cx + x, cy + y, col);
        }
    }
}

void drawSpider(WorldView& r, int x, int y, const Creature& c) {
    static const uint32_t body = hexU32("#3b2a1f"), dark = hexU32("#24180f"), hi = hexU32("#6a5039"), leg = hexU32("#2b1e15"), eye = hexU32("#c9b26a");
    const int f = c.frame, d = c.dir;
    // legs: 4 pairs, knees up
    for (int k = 0; k < 4; k++) {
        const double off = (k - 1.5) * 1.3;
        const int lift = ((k + f) & 1) ? -1 : 0;
        for (int s : {-1, 1}) {
            const double kx = x + js::round(off + s * 2.5), ky = y - 3 + lift;
            const double fx = x + js::round(off * 1.6 + s * 4.5), fy = y + 1;
            line(r, x + js::round(off * 0.5), y - 1, kx, ky, leg);
            line(r, kx, ky, fx, fy, leg);
        }
    }
    // abdomen (behind) and cephalothorax
    blob(r, x - d * 2, y - 2, 2.4, 1.9, body, hi, dark);
    blob(r, x + d * 1.5, y - 2, 1.5, 1.3, dark, body, dark);
    r.plot(x + d * 3, y - 3, eye);
}

void drawCentipede(WorldView& r, int x, int y, const Creature& c) {
    static const uint32_t a = hexU32("#a4521f"), b = hexU32("#7d3a16"), leg = hexU32("#c9894a"), head = hexU32("#5a2810");
    std::vector<std::array<int, 2>> segs{{x, y}};
    for (size_t k = 0; k < c.trail.size() && k < 12; k++) segs.push_back(c.trail[k]);
    for (int k = int(segs.size()) - 1; k >= 0; k--) {
        const int sx = segs[size_t(k)][0], sy = segs[size_t(k)][1];
        r.plot(sx, sy, k % 2 ? a : b);
        r.plot(sx, sy - 1, a);
        const int lf = (k + c.frame) & 1;
        r.plot(sx - (lf ? 1 : 0), sy + 1, leg);
        r.plot(sx + (lf ? 0 : 1), sy - 2, leg);
    }
    r.plot(x + c.dir, y - 1, head);
    r.plot(x + c.dir * 2, y - 2, leg);
    r.plot(x + c.dir * 2, y, leg);
}

void drawMole(WorldView& r, int x, int y, const Creature& c) {
    static const uint32_t a = hexU32("#3d3633"), b = hexU32("#4f4643"), cc = hexU32("#2c2624"), nose = hexU32("#e59a9a"), claw = hexU32("#e6d6c4");
    blob(r, x, y, 6.5, 3.6, a, b, cc);
    const int d = c.dir;
    r.plot(x + d * 7, y, nose); r.plot(x + d * 7, y - 1, nose); r.plot(x + d * 8, y, nose);
    const int f = c.frame;
    for (int k = 0; k < 3; k++) { r.plot(x + d * (5 + k), y + 2 + (f ? 1 : 0), claw); r.plot(x + d * (4 + k), y + 3, claw); }
    r.plot(x + d * 5, y - 2, cc);
}

void drawBird(WorldView& r, int x, int y, const Creature& c) {
    static const uint32_t a = hexU32("#3d3b45"), b = hexU32("#5b5866"), beak = hexU32("#e0a83a");
    const int d = c.dir;
    for (int k = -2; k <= 2; k++) r.plot(x + k * d, y, a);
    r.plot(x + 3 * d, y - 1, a);
    r.plot(x + 4 * d, y - 1, beak);
    r.plot(x - 3 * d, y + 1, a);
    const int up = c.frame ? -1 : 1;
    for (int k = 1; k <= 4; k++) r.plotf(x - 1 * d + (k > 2 ? -d : 0), y + up * k * 0.8, b);
    for (int k = 1; k <= 3; k++) r.plotf(x + 1 * d, y + up * k * 0.8, b);
}

void drawWorm(WorldView& r, int x, int y, const Creature& c) {
    static const uint32_t a = hexU32("#cf857e"), b = hexU32("#b96f69"), cc = hexU32("#e3a29b");
    std::vector<std::array<int, 2>> segs{{x, y}};
    for (size_t k = 0; k < c.trail.size() && k < 7; k++) segs.push_back(c.trail[k]);
    for (size_t k = 0; k < segs.size(); k++) r.plot(segs[k][0], segs[k][1], k == 0 ? cc : k % 3 == 1 ? b : a);
    if (segs.size() < 6)
        for (int k = 1; k < 6; k++) r.plot(x - c.dir * k, y, k % 2 ? a : b);
}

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

const Species& raiderSpecies(const std::string& seed, const std::string& ownSpecies) {
    std::vector<const Species*> others;
    for (const Species& s : speciesList()) if (s.key != ownSpecies) others.push_back(&s);
    const int c0 = seed.empty() ? 0 : static_cast<unsigned char>(seed[0]);
    return *others[size_t(c0 + int(others.size())) % others.size()];
}

void drawCreatures(WorldView& r, const Creatures& cr, const AntSprites& raiderSprites, double zoom, const std::vector<uint32_t>& lut) {
    for (const Creature& c : cr.list) {
        if (!c.alive || !r.inView(c.x, c.y, 14)) continue;
        const int x = int(js::round(c.x)), y = int(js::round(c.y));
        switch (c.type) {
            case CreatureType::Spider: drawSpider(r, x, y, c); break;
            case CreatureType::Centipede: drawCentipede(r, x, y, c); break;
            case CreatureType::Mole: drawMole(r, x, y, c); break;
            case CreatureType::Bird: drawBird(r, x, y, c); break;
            case CreatureType::Worm: drawWorm(r, x, y, c); break;
            case CreatureType::Raider: {
                // a worker of another species (no role colours)
                Ant fake;
                fake.x = x; fake.y = y; fake.dir = c.dir > 0 ? 0 : 8; fake.frame = c.frame;
                fake.caste = Caste::Worker; fake.callow = 0;
                fake.carry = c.carry ? Carry::BROOD : Carry::NONE;
                drawAnt(r, fake, raiderSprites, RoleView::Off, zoom, lut);
                break;
            }
            default: break;
        }
    }
}

} // namespace ant
