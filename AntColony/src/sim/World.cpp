#include "sim/World.h"

#include <algorithm>
#include <cmath>

#include "core/Hash.h"
#include "core/JsMath.h"
#include "core/Noise.h"
#include "core/Rng.h"
#include "sim/Data.h"

namespace ant {

World::World(int W_, int H_)
    : W(W_), H(H_), N(W_ * H_), CW((W_ + 31) / 32), CH((H_ + 31) / 32), waterTable(H_) {
    mat.init(W, H, M::OOB);
    sub.init(W, H); moist.init(W, H); shade.init(W, H); bg.init(W, H); flags.init(W, H); stamp.init(W, H);
    pher.init(W, H);
    surf.assign(size_t(W), 0);
    chunk.assign(size_t(CW) * CH, 0);
}

void World::wake(int x, int y) {
    if (!inb(x, y)) return;
    const int cx = x >> 5, cy = y >> 5, c = cy * CW + cx;
    chunk[size_t(c)] = 3;
    const int lx = x & 31, ly = y & 31;
    if (lx == 0 && cx > 0) chunk[size_t(c - 1)] = 3;
    else if (lx == 31 && cx < CW - 1) chunk[size_t(c + 1)] = 3;
    if (ly == 0 && cy > 0) chunk[size_t(c - CW)] = 3;
    else if (ly == 31 && cy < CH - 1) chunk[size_t(c + CW)] = 3;
}

int World::colTop(int x) const {
    int y = 0;
    while (y < H && mat[y * W + x] == M::AIR) y++;
    return y;
}

int World::groundAir(int x) const {
    int y = surf[size_t(x)] - 1;
    while (y > 1 && mat[y * W + x] != M::AIR) y--;
    return y;
}

bool World::guardsIntact() const {
    return mat.guardsIntact() && sub.guardsIntact() && moist.guardsIntact() && shade.guardsIntact() &&
           bg.guardsIntact() && flags.guardsIntact() && stamp.guardsIntact() && pher.guardsIntact();
}

// ---- Terrain generation (exact port of AS.generateTerrain) ---------------------------------
// Note: C++ does not evaluate function arguments left-to-right like JS, so every RNG call that
// appears in an argument list in the JS is hoisted into a local in the same order here.
void generateTerrain(World& world, Rng& rng, const Biome& biome) {
    const int W = world.W, H = world.H;
    Rng noiseRng = rng.fork("terrain");
    const Noise noise(noiseRng);
    const double base = js::round(H * 0.27);
    world.surfBase = base;

    // Ground line: broad hills + small bumps, sometimes a gentle basin that will collect rain.
    struct Basin { double x, w, d; };
    bool hasBasin = rng.chance(0.35);
    Basin basin{};
    if (hasBasin) {
        const double bx = rng.range(0.15, 0.85) * W;
        const double bw = rng.range(60, 160);
        const double bd = rng.range(5, 12);
        basin = {bx, bw, bd};
    }
    const double tilt = rng.range(-1, 1) * biome.surfAmp * 0.5;
    for (int x = 0; x < W; x++) {
        double s = base + noise.fbm1(x * biome.hillFreq, 4) * biome.surfAmp * 2.2
                 + noise.fbm1(x * 0.035, 2, 7) * 2.2 + tilt * (static_cast<double>(x) / W - 0.5);
        if (hasBasin) {
            const double t = (x - basin.x) / basin.w;
            if (std::fabs(t) < 1) s += basin.d * (0.5 + 0.5 * std::cos(t * 3.141592653589793));
        }
        world.surf[size_t(x)] = js::toI16(js::round(s));
    }

    // Soil strata
    std::vector<int16_t> bedTop(static_cast<size_t>(W));
    const double bedBase = H - rng.range(14, 28);
    for (int x = 0; x < W; x++) bedTop[size_t(x)] = js::toI16(js::round(bedBase + noise.fbm1(x * 0.01, 3, 50) * 8));

    const double topT = rng.range(biome.topsoil[0], biome.topsoil[1]);
    std::vector<SoilLayer> layers;
    std::vector<int16_t> topLayer(static_cast<size_t>(W));
    for (int x = 0; x < W; x++) topLayer[size_t(x)] = js::toI16(js::round(world.surf[size_t(x)] + topT + noise.fbm1(x * 0.02, 2, 3) * 3));
    double cum = topT;
    int prev = -1, k = 0;
    while (cum < bedBase - base) {
        int m = 0;
        for (int tries = 0; tries < 6; tries++) { m = rng.weighted(biome.layers); if (m != prev) break; }
        const double thick = rng.range(28, 110);
        std::vector<int16_t> top(static_cast<size_t>(W));
        const double wav = rng.range(4, 14);
        const double fq = rng.range(0.006, 0.016);
        for (int x = 0; x < W; x++) {
            top[size_t(x)] = js::toI16(js::round(js::lerp(world.surf[size_t(x)], base, 0.7) + cum + noise.fbm1(x * fq, 3, 11 + k * 13.7) * wav));
            if (top[size_t(x)] < topLayer[size_t(x)]) top[size_t(x)] = topLayer[size_t(x)];
        }
        layers.push_back({static_cast<uint8_t>(m), std::move(top)});
        cum += thick; prev = m; k++;
    }

    auto& mat = world.mat;
    auto& shade = world.shade;
    for (int x = 0; x < W; x++) {
        for (int y = 0; y < H; y++) {
            const int i = y * W + x;
            if (y < world.surf[size_t(x)]) { mat[i] = M::AIR; world.bg[i] = 0; continue; }
            world.bg[i] = 1;
            if (y >= bedTop[size_t(x)]) { mat[i] = M::BEDROCK; continue; }
            if (y < topLayer[size_t(x)]) { mat[i] = M::TOPSOIL; continue; }
            uint8_t m = layers.empty() ? M::LOAM : layers[0].mat;
            for (const auto& l : layers) if (y >= l.top[size_t(x)]) m = l.mat;
            mat[i] = m;
        }
    }

    // Lenses / pockets of different soil
    const double lensCount = js::round(biome.lenses * W / 1200);
    for (int n = 0; n < lensCount; n++) {
        const uint8_t lm = rng.weighted(biome.layers);
        const double cx = rng.range(0, W);
        const double cy = rng.range(base + 30, bedBase - 20);
        const double rx = rng.range(12, 48);
        const double ry = rng.range(4, 14);
        const double off = rng.range(0, 100);
        for (int y = int(std::floor(cy - ry - 3)); y <= cy + ry + 3; y++) {
            for (int x = int(std::floor(cx - rx - 3)); x <= cx + rx + 3; x++) {
                if (!world.inb(x, y)) continue;
                const int i = y * W + x;
                if (!MP.soil[mat[i]] || mat[i] == M::TOPSOIL) continue;
                const double dx = (x - cx) / rx, dy = (y - cy) / ry;
                if (dx * dx + dy * dy + noise.n2(x * 0.15 + off, y * 0.15) * 0.45 < 1) mat[i] = lm;
            }
        }
    }

    // Rocks
    auto placeRock = [&](double cx, double cy, double rx, double ry) {
        const double off = rng.range(0, 100);
        for (int y = int(std::floor(cy - ry - 2)); y <= cy + ry + 2; y++) {
            for (int x = int(std::floor(cx - rx - 2)); x <= cx + rx + 2; x++) {
                if (!world.inb(x, y)) continue;
                const double dx = (x - cx) / rx, dy = (y - cy) / ry;
                const double d = dx * dx + dy * dy + noise.n2(x * 0.35 + off, y * 0.35) * 0.35;
                if (d < 1) {
                    const int i = y * W + x;
                    if (mat[i] == M::BEDROCK) continue;
                    mat[i] = M::ROCK;
                    // lit from the top-left, darker towards the rim
                    const double l = 0.62 - dx * 0.22 - dy * 0.32 - d * 0.25 + noise.n2(x * 0.6, y * 0.6 + off) * 0.12;
                    shade[i] = js::toU8(js::clamp(js::round(l * 255), 0, 255));
                }
            }
        }
    };
    const double rockCount = js::round(biome.rocks * 75 * W / 1200);
    for (int n = 0; n < rockCount; n++) {
        const double r = 1.4 + std::pow(rng.next(), 2.7) * 15;
        const double cx = rng.range(0, W);
        const double sy = world.surf[size_t(std::min(W - 1, std::max(0, int(std::floor(cx)))))];
        const double cy = sy + 10 + std::pow(rng.next(), 0.75) * (bedBase - sy - 10);
        const double rx = r * rng.range(0.9, 1.5);
        const double ry = r * rng.range(0.6, 1.0);
        placeRock(cx, cy, rx, ry);
    }
    const double surfaceRocks = js::round(rng.range(0, 3.5) * biome.rocks);
    world.surfaceRocks.clear();
    for (int n = 0; n < surfaceRocks; n++) {
        const double x = rng.range(20, W - 20);
        const double r = rng.range(3, 9);
        placeRock(x, world.surf[size_t(std::floor(x))] + r * 0.3, r * 1.4, r);
        world.surfaceRocks.push_back(x);
    }

    // Groundwater + initial moisture
    const double wt = js::round(base + rng.range(biome.waterTable[0], biome.waterTable[1]));
    world.waterTable = std::min(wt, bedBase + 40);
    const double hum = biome.climate.humidity;
    for (int x = 0; x < W; x++) {
        for (int y = world.surf[size_t(x)]; y < H; y++) {
            const int i = y * W + x;
            const uint8_t m = mat[i];
            if (!MP.moistHold[m]) continue;
            double v = MP.fieldCap[m] * (0.35 + hum * 0.6);
            const double toWT = world.waterTable - y;
            if (toWT <= 0) v = 255;
            else if (toWT < 30) v = js::lerp(255, v, toWT / 30);
            const double jitter = rng.range(-8, 8);
            world.moist[i] = js::toU8(js::clamp(js::round(v + jitter), 0, 255));
        }
    }

    // Per-cell texture variation (rocks already have lighting baked in)
    const uint32_t sInt = rng.u32() & 0xffffu;
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            const int i = y * W + x;
            if (mat[i] != M::ROCK) {
                uint32_t h = hash2(x, y, int32_t(sInt)) & 255u;
                // subtle horizontal banding for sedimentary feel
                if (MP.soil[mat[i]] && ((hash2(x >> 3, y, int32_t(sInt + 1)) & 15u) == 0)) h = h >> 1;
                shade[i] = static_cast<uint8_t>(h);
            }
        }
    }
    world.layers = std::move(layers);
    world.bedTop = std::move(bedTop);
}

} // namespace ant
