#include "sim/Materials.h"

#include "core/Color.h"
#include "core/JsMath.h"

namespace ant {

const std::array<std::string_view, M::COUNT> MAT_NAMES = {
    "Air", "Topsoil", "Loam", "Sand", "Clay", "Gravel", "Bedrock", "Rock", "Water",
    "Loose soil", "Food", "Dead ant", "Mold & waste", "Snow", "Ice", "Leaf litter", "Root"};
const std::array<std::string_view, FoodT::COUNT> FOOD_NAMES = {"Seed", "Fruit", "Insect", "Honeydew", "Grain", "Worm"};
const std::array<int, FoodT::COUNT> FOOD_VALUE = {2, 3, 4, 2, 2, 4};

static MatProps makeProps() {
    MatProps p{};
    for (int m = 0; m < M::COUNT; m++) p.solid[m] = (m != M::AIR && m != M::WATER) ? 1 : 0;
    for (int m : {M::LOOSE, M::FOOD, M::CORPSE, M::WASTE, M::SNOW, M::LITTER}) p.granular[m] = 1;
    for (int m : {M::TOPSOIL, M::LOAM, M::SAND, M::CLAY, M::GRAVEL}) { p.soil[m] = 1; p.moistHold[m] = 1; }
    p.moistHold[M::LOOSE] = 1;

    p.dig[M::TOPSOIL] = 40; p.dig[M::LOAM] = 50; p.dig[M::SAND] = 26; p.dig[M::CLAY] = 120; p.dig[M::GRAVEL] = 90;
    p.dig[M::LOOSE] = 10; p.dig[M::FOOD] = 6; p.dig[M::CORPSE] = 6; p.dig[M::WASTE] = 6; p.dig[M::SNOW] = 8;
    p.dig[M::LITTER] = 8; p.dig[M::ICE] = 220;

    p.perm[M::TOPSOIL] = 0.45f; p.perm[M::LOAM] = 0.35f; p.perm[M::SAND] = 0.9f; p.perm[M::CLAY] = 0.04f;
    p.perm[M::GRAVEL] = 1.0f; p.perm[M::LOOSE] = 0.7f; p.perm[M::LITTER] = 0.8f; p.perm[M::SNOW] = 0.5f;

    p.fieldCap[M::TOPSOIL] = 150; p.fieldCap[M::LOAM] = 140; p.fieldCap[M::SAND] = 55; p.fieldCap[M::CLAY] = 205;
    p.fieldCap[M::GRAVEL] = 25; p.fieldCap[M::LOOSE] = 90;

    p.stab[M::SAND] = 2.6e-5f; p.stab[M::GRAVEL] = 2.2e-5f; p.stab[M::LOAM] = 9e-6f; p.stab[M::TOPSOIL] = 6e-6f;
    p.stab[M::CLAY] = 1.5e-6f;

    p.erode[M::SAND] = 1; p.erode[M::GRAVEL] = 0.4f; p.erode[M::LOAM] = 0.5f; p.erode[M::TOPSOIL] = 0.35f;
    p.erode[M::CLAY] = 0.04f; p.erode[M::LOOSE] = 1.6f; p.erode[M::LITTER] = 1.2f;

    p.slide[M::LOOSE] = 0.85f; p.slide[M::FOOD] = 0.6f; p.slide[M::CORPSE] = 0.7f; p.slide[M::WASTE] = 0.7f;
    p.slide[M::SNOW] = 0.35f; p.slide[M::LITTER] = 0.3f;
    return p;
}
const MatProps MP = makeProps();

int visualId(uint8_t m, uint8_t sub) {
    if (m == M::LOOSE) return Vis::LOOSE_BASE + (MP.soil[sub] ? sub : M::SAND);
    if (m == M::FOOD) return Vis::FOOD_BASE + (sub <= 5 ? sub : 0);
    return m;
}

static std::array<Palette, Vis::COUNT> makePalettes() {
    std::array<Palette, Vis::COUNT> pal{};
    auto setPal = [&](int v, std::array<const char*, 4> hex) {
        pal[v].present = true;
        for (int s = 0; s < 4; s++) {
            const Rgb c = hexRgb(hex[s]);
            pal[v].rgb[s] = {int(c[0]), int(c[1]), int(c[2])};
        }
    };
    setPal(Vis::TUNNEL, {"#40281a", "#452c1d", "#4a3020", "#4f3423"});
    setPal(M::TOPSOIL, {"#7c5c40", "#866548", "#906e50", "#9a7858"});
    setPal(M::LOAM, {"#b18c66", "#ba956e", "#c29e77", "#caa780"});
    setPal(M::SAND, {"#d2ae78", "#d8b581", "#debd8a", "#e4c594"});
    setPal(M::CLAY, {"#bd7a51", "#c4835a", "#cb8c63", "#d2966d"});
    setPal(M::GRAVEL, {"#8a8172", "#9c9282", "#a89e8d", "#b4aa98"});
    setPal(M::BEDROCK, {"#57534f", "#605b57", "#69645f", "#726c67"});
    setPal(M::ROCK, {"#5e5e63", "#76767c", "#8f8f95", "#a9a9ae"});
    setPal(M::WATER, {"#2c639c", "#336ca6", "#3a76b0", "#4282bd"});
    setPal(M::FOOD, {"#b38f36", "#c9a13f", "#d6af4a", "#e2bd57"});
    setPal(M::CORPSE, {"#211913", "#2b211b", "#33271f", "#3b2d24"});
    setPal(M::WASTE, {"#5d6849", "#6b7656", "#7a8566", "#86916f"});
    setPal(M::SNOW, {"#d9e3eb", "#e5edf3", "#eff4f8", "#f9fbfd"});
    setPal(M::ICE, {"#93bfdb", "#a3cbe4", "#b2d6ec", "#c1e0f2"});
    setPal(M::LITTER, {"#86441f", "#a35a26", "#bf7a2e", "#9a6a2a"});
    setPal(M::ROOT, {"#4f3523", "#5a3e28", "#654630", "#704f37"});
    // Loose soil: slightly lighter/darker crumbly version of the source soil (rounded like the JS hex round-trip)
    for (int m : {M::TOPSOIL, M::LOAM, M::SAND, M::CLAY, M::GRAVEL}) {
        Palette& lp = pal[Vis::LOOSE_BASE + m];
        lp.present = true;
        for (int s = 0; s < 4; s++) {
            const double f = (s % 2) ? 1.07 : 0.93;
            for (int k = 0; k < 3; k++) lp.rgb[s][k] = int(js::round(js::clamp(pal[m].rgb[s][k] * f, 0, 255)));
        }
    }
    setPal(int(Vis::FOOD_BASE) + int(FoodT::SEED), {"#b38f36", "#c9a13f", "#d6af4a", "#e2bd57"});
    setPal(int(Vis::FOOD_BASE) + int(FoodT::BERRY), {"#9c1f2a", "#b52834", "#cc3a44", "#dd545c"});
    setPal(int(Vis::FOOD_BASE) + int(FoodT::INSECT), {"#2f3a1c", "#3d4a24", "#4d5a2c", "#606d38"});
    setPal(int(Vis::FOOD_BASE) + int(FoodT::HONEY), {"#c47e18", "#d98e1f", "#e59e2a", "#efae38"});
    setPal(int(Vis::FOOD_BASE) + int(FoodT::GRAIN), {"#cfb67c", "#d8c088", "#e0c993", "#e8d29e"});
    setPal(int(Vis::FOOD_BASE) + int(FoodT::WORM), {"#b06463", "#c97b7b", "#d48a88", "#de9995"});
    return pal;
}

const std::array<Palette, Vis::COUNT>& palettes() {
    static const std::array<Palette, Vis::COUNT> p = makePalettes();
    return p;
}

std::vector<uint32_t> buildColorLUT() {
    std::vector<uint32_t> lut(Vis::COUNT * 4 * 8 * 2 * 8, 0);
    const auto& pal = palettes();
    for (int v = 0; v < Vis::COUNT; v++) {
        if (!pal[v].present) continue;
        // JS: v === TUNNEL || P.moistHold[v] || (v >= LOOSE_BASE && v < FOOD_BASE)  (moistHold indexed by vis id)
        const bool wetting = v == Vis::TUNNEL || (v < 256 && MP.moistHold[v]) || (v >= Vis::LOOSE_BASE && v < Vis::FOOD_BASE);
        for (int s = 0; s < 4; s++) {
            const auto& base = pal[v].rgb[s];
            for (int mo = 0; mo < 8; mo++) {
                const double w = wetting ? mo / 7.0 : 0;
                for (int r = 0; r < 2; r++) {
                    for (int d = 0; d < 8; d++) {
                        const double f = (1 - 0.26 * w) * (r ? 0.74 : 1) * (1 - 0.2 * d / 7);
                        const double rr = base[0] * f * (1 - 0.1 * w);
                        const double gg = base[1] * f * (1 - 0.05 * w);
                        const double bb = base[2] * f * (1 + 0.04 * w);
                        lut[lutIndex(v, s, mo, r, d)] = rgba(js::clamp(rr, 0, 255), js::clamp(gg, 0, 255), js::clamp(bb, 0, 255));
                    }
                }
            }
        }
    }
    return lut;
}

} // namespace ant
