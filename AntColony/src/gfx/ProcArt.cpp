#include "gfx/ProcArt.h"

#include <algorithm>
#include <cmath>

#include "core/Color.h"
#include "core/JsMath.h"
#include "core/Noise.h"
#include "core/Rng.h"

namespace ant {

CloudSet makeClouds(Rng& rng) {
    static const char* tones[3][3] = {
        {"#f5f7f9", "#dfe5ec", "#c9d1db"},
        {"#c3cad3", "#a9b1bc", "#949ca8"},
        {"#7f8792", "#69717c", "#575e68"},
    };
    CloudSet set;
    for (int s = 0; s < 16; s++) {
        const int w = rng.irange(24, 60);
        const int h = int(js::round(w * rng.range(0.3, 0.45)));
        struct Puff { double x, y, r; };
        std::vector<Puff> puffs;
        const int n = rng.irange(4, 8);
        for (int k = 0; k < n; k++) {
            const double px = rng.range(0.15, 0.85) * w;
            const double r = rng.range(0.18, 0.36) * w * (1 - std::fabs(px / w - 0.5));
            const double py = h - r * rng.range(0.7, 1.1) - 2;
            puffs.push_back({px, py, std::max(4.0, r)});
        }
        for (int ti = 0; ti < 3; ti++) {
            CloudSprite sp;
            sp.w = w; sp.h = h;
            sp.px.assign(size_t(w) * size_t(h), 0);
            for (int y = 0; y < h; y++) {
                for (int x = 0; x < w; x++) {
                    bool inside = false;
                    double light = 0;
                    for (const auto& p : puffs) {
                        const double dx = x - p.x, dy = y - p.y;
                        if (dx * dx + dy * dy <= p.r * p.r && y < h - 1) {
                            inside = true;
                            light = std::max(light, -dy / p.r * 0.8 - dx / p.r * 0.2);
                        }
                    }
                    if (!inside) continue;
                    const int k = light > 0.35 ? 0 : light > -0.2 ? 1 : 2;
                    sp.px[size_t(y) * w + x] = hexU32(tones[ti][k]);
                }
            }
            set.tones[size_t(ti)].push_back(std::move(sp));
        }
    }
    return set;
}

std::array<BackdropLayer, 2> makeBackdropShapes(Rng& rng, int W, double base, const std::string& style) {
    std::array<BackdropLayer, 2> layers;
    for (int L = 0; L < 2; L++) {
        BackdropLayer& layer = layers[size_t(L)];
        const double amp = style == "mesa" ? 34 : style == "flat" ? 10 : 18;
        const double off = rng.range(0, 1000);
        Rng nrng = rng.fork("bd" + std::to_string(L));
        const Noise n2(nrng);
        for (int x = 0; x <= W; x += 4) {
            double h = n2.fbm1(x * 0.004 + off, 3) * amp + amp * 0.6;
            if (style == "mesa" && L == 0) h = js::round(h / 12) * 12 + 6;
            layer.hills.push_back({double(x), base - 6 - std::max(2.0, h) * (L == 0 ? 1.3 : 0.7)});
        }
        double density = 0.06;
        if (style == "round") density = 0.07;
        else if (style == "mixed") density = 0.09;
        else if (style == "mesa") density = 0.012;
        else if (style == "flat") density = 0.018;
        else if (style == "jungle") density = 0.11;
        const double count = js::round(W * density * (L == 0 ? 1.15 : 0.8));
        for (int k = 0; k < count; k++) {
            BackdropItem it;
            it.x = rng.range(-10, W + 10);
            it.kind = "round";
            if (style == "mixed" && rng.chance(0.45)) it.kind = "pine";
            if (style == "jungle" && rng.chance(0.25)) it.kind = "palm";
            if (style == "mesa") it.kind = rng.chance(0.6) ? "shrub" : "round";
            const double s = L == 0 ? rng.range(0.6, 1.05) : rng.range(0.8, 1.35);
            it.h = rng.range(38, 80) * s;
            it.r = rng.range(9, 17) * s;
            it.puffs = rng.irange(1, 3);
            it.off = rng.next();
            layer.items.push_back(std::move(it));
        }
        std::stable_sort(layer.items.begin(), layer.items.end(), [](const BackdropItem& a, const BackdropItem& b) { return a.h < b.h; });
        layer.p = L == 0 ? 0.35 : 0.6;
    }
    return layers;
}

std::vector<Star> makeStars(Rng& rng) {
    std::vector<Star> stars;
    for (int k = 0; k < 220; k++) {
        const double x = rng.next();
        const double y = rng.next() * 0.75;
        const double ph = rng.next();
        const double s = rng.range(0.5, 1.6);
        stars.push_back({x, y, ph, s});
    }
    return stars;
}

RenderArt makeRenderArt(const std::string& seed, int worldW, double surfBase, const std::string& backdropStyle) {
    Rng rng(seed + ":render");
    RenderArt art;
    art.clouds = makeClouds(rng);
    art.backdrop = makeBackdropShapes(rng, worldW, surfBase, backdropStyle);
    art.stars = makeStars(rng);
    return art;
}

} // namespace ant
