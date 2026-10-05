// Pixel-art plant raster: exact port of the drawing functions in plants.js.
// Every RNG call happens in the same order as the JS (arguments are hoisted into locals,
// and JS loop conditions that call the RNG are kept as conditions that call the RNG).
#include <algorithm>
#include <array>
#include <cmath>
#include <unordered_map>

#include "core/Color.h"
#include "core/JsMath.h"
#include "core/Rng.h"
#include "sim/Materials.h"
#include "sim/Plants.h"
#include "sim/World.h"

namespace ant {

namespace {

constexpr double PI = 3.141592653589793;

uint32_t C(const char* hex) {
    static std::unordered_map<const char*, uint32_t> cache;
    auto it = cache.find(hex);
    if (it != cache.end()) return it->second;
    const uint32_t v = hexU32(hex);
    cache.emplace(hex, v);
    return v;
}

using Pal4 = std::array<const char*, 4>;
using Pal3 = std::array<const char*, 3>;
using Pal2 = std::array<const char*, 2>;

const Pal4 GRASS_0 = {"#4c8733", "#5f9d3e", "#76b34b", "#90c65d"};
const Pal4 GRASS_1 = {"#447d2e", "#578f38", "#6ba544", "#82b953"};
const Pal4 GRASS_2 = {"#7f7a35", "#968c3d", "#ad9e48", "#c2b259"};
const Pal4 GRASS_3 = {"#6e6447", "#7f7452", "#8f845e", "#9f9469"};
const Pal4 GRASS_MILD = {"#4d7a33", "#5f8c3c", "#729f47", "#86b154"};
const Pal4 LEAF_0 = {"#3b7530", "#4a8b37", "#5fa141", "#7aba53"};
const Pal4 LEAF_1 = {"#2d652c", "#3b7a33", "#4f903c", "#66a647"};
const Pal4 LEAF_2 = {"#8a4a1f", "#b0622a", "#cf8a35", "#e2b04a"};
const Pal4 LEAF_25 = {"#7a2a1f", "#9e3a28", "#c0533a", "#d8764a"};
const Pal4 LEAF_27 = {"#8a7a1f", "#ab9a2a", "#c9b83a", "#e0cf55"};
const Pal4 LEAF_MILD = {"#2f6a2e", "#3c7c34", "#4e8f3c", "#62a246"};
const Pal4 PINE = {"#1d4631", "#275539", "#326643", "#3f774f"};
const Pal4 OLIVE = {"#55664a", "#677a58", "#7b8e68", "#90a279"};
const Pal4 BARK = {"#3f2c20", "#4b3527", "#5a4030", "#6a4c39"};
const Pal4 BIRCH = {"#bdb8ac", "#d4cfc4", "#e8e4dc", "#2b2522"};
const Pal3 STEM = {"#466f2d", "#567f34", "#68923f"};
const Pal3 DEAD = {"#7a6a4a", "#8f7f5f", "#a39370"};
const Pal4 SUCC = {"#3f6f5e", "#4f7f6b", "#5f917a", "#72a48b"};
const Pal4 CACT = {"#335f3a", "#3f7a45", "#4f8f52", "#62a463"};
const Pal4 TALL_AUTUMN = {"#a8873a", "#bd9b45", "#cfae52", "#dcbf63"};
const Pal4 ACACIA = {"#4f6b2a", "#5f7d33", "#73913e", "#88a64b"};
const Pal3 FERN_AUTUMN = {"#7a6a2a", "#91803a", "#a8964a"};
const Pal3 FERN_GREEN = {"#2f6a2e", "#3e7f34", "#56963f"};

struct FlowerCol { Pal2 petal; const char* center; };
FlowerCol flowerCol(const std::string& kind) {
    if (kind == "buttercup") return {{"#f4d22f", "#d9b322"}, "#c9951b"};
    if (kind == "poppy") return {{"#de3a30", "#b82b24"}, "#2b1d1a"};
    if (kind == "clover") return {{"#e0a0c4", "#c27aa2"}, "#b56592"};
    if (kind == "goldenrod") return {{"#efc63c", "#d2a42a"}, "#efc63c"};
    if (kind == "lavender") return {{"#a88bd0", "#8669b4"}, "#a88bd0"};
    if (kind == "bluebell") return {{"#7d8ae0", "#5c69c2"}, "#5c69c2"};
    if (kind == "foxglove") return {{"#d27ab4", "#a85590"}, "#f2d6e6"};
    if (kind == "coneflower") return {{"#c77bb8", "#a35c96"}, "#6b3a1e"};
    if (kind == "hibiscus") return {{"#e8434f", "#c22d3a"}, "#f5d24a"};
    if (kind == "bird") return {{"#f08a2a", "#3b5bd0"}, "#2f6a2e"};
    if (kind == "desertmarigold") return {{"#f6d83a", "#e2bb22"}, "#d89a16"};
    return {{"#f6f3e8", "#d8d3c3"}, "#e5b12a"};   // daisy (and the JS fallback)
}

class Draw {
public:
    Draw(std::vector<uint32_t>& buf, const World& w) : buf_(buf), world_(w), W_(w.W), H_(w.H) {}
    void px(double xd, double yd, const char* hex) {
        const double xr = js::round(xd), yr = js::round(yd);
        if (xr < 0 || yr < 0 || xr >= W_ || yr >= H_) return;
        const int x = int(xr), y = int(yr);
        const int i = y * W_ + x;
        if (world_.bg[i] == 1 && world_.mat[i] != M::AIR) return;
        buf_[size_t(i)] = C(hex);
        if (x < minX) minX = x; if (x > maxX) maxX = x;
        if (y < minY) minY = y; if (y > maxY) maxY = y;
    }
    void line(double x0, double y0, double x1, double y1, const char* hex, int thick = 1) {
        const double n = std::max({std::fabs(x1 - x0), std::fabs(y1 - y0), 1.0});
        for (int s = 0; s <= n; s++) {
            const double x = x0 + (x1 - x0) * s / n, y = y0 + (y1 - y0) * s / n;
            px(x, y, hex);
            if (thick > 1) px(x + 1, y, hex);
            if (thick > 2) px(x - 1, y, hex);
        }
    }
    // Shaded blob lit from the top-left.
    void blob(double cx, double cy, double r, const Pal4& pal, Rng& rng, double lightBias, double gcx, double gcy, double gr) {
        const double r2 = r * r;
        for (int y = int(std::floor(cy - r)); y <= cy + r; y++) {
            for (int x = int(std::floor(cx - r)); x <= cx + r; x++) {
                const double dx = x - cx, dy = y - cy;
                if (dx * dx + dy * dy > r2) continue;
                const double nl = -0.45 * dx / r - 0.65 * dy / r;
                const double gl = -0.35 * (x - gcx) / gr - 0.5 * (y - gcy) / gr;
                const double l = 0.5 + nl * 0.45 + gl * 0.45 + lightBias + (rng.next() - 0.5) * 0.18;
                const int k = l < 0.28 ? 0 : l < 0.5 ? 1 : l < 0.72 ? 2 : 3;
                px(x, y, pal[size_t(k)]);
            }
        }
    }
    PlantBounds bounds() const { return {minX, maxX, minY, maxY}; }

private:
    std::vector<uint32_t>& buf_;
    const World& world_;
    int W_, H_;
    int minX = 1000000000, maxX = -1000000000, minY = 1000000000, maxY = -1000000000;
};

using Blob = std::array<double, 3>;   // x, y, r

const Pal4& grassPal(int season, bool mild) {
    if (mild && season == 3) return GRASS_MILD;
    switch (season) { case 0: return GRASS_0; case 1: return GRASS_1; case 2: return GRASS_2; default: return GRASS_3; }
}

const Pal4& leafPal(int season, bool mild, Rng& rng) {
    if (mild && season == 3) return LEAF_MILD;
    if (season == 2) {
        static const std::array<const Pal4*, 3> autumn = {&LEAF_2, &LEAF_25, &LEAF_27};
        return *autumn[size_t(rng.next() * 3)];
    }
    return season == 0 ? LEAF_0 : LEAF_1;   // JS: LEAF[season] || LEAF[1]
}

void sortBlobsDesc(std::vector<Blob>& blobs) {
    std::stable_sort(blobs.begin(), blobs.end(), [](const Blob& a, const Blob& b) { return a[1] > b[1]; });
}

void drawGrass(Draw& d, Rng& rng, const Plant& p, int season, bool mild) {
    const Pal4& pal = grassPal(season, mild);
    const int n = rng.irange(3, 7);
    for (int b = 0; b < n; b++) {
        const int bx = p.x + rng.irange(-2, 2);
        const double h = std::max(3.0, js::round(rng.range(4, 11) * p.size * (season == 3 && !mild ? 0.6 : 1)));
        const double lean = rng.range(-1, 1);
        for (int t = 0; t < h; t++) {
            const double f = t / h;
            d.px(bx + lean * f * f * h * 0.45, p.y - 1 - t, pal[f < 0.3 ? 0 : f < 0.6 ? 1 : f < 0.85 ? 2 : 3]);
        }
    }
}

void drawTallGrass(Draw& d, Rng& rng, const Plant& p, int season, bool mild) {
    const Pal4& pal = season == 2 ? TALL_AUTUMN : grassPal(season, mild);
    const int n = rng.irange(2, 4);
    for (int b = 0; b < n; b++) {
        const int bx = p.x + rng.irange(-2, 2);
        const double h = js::round(rng.range(14, 30) * p.size * (season == 3 && !mild ? 0.7 : 1));
        const double lean = rng.range(-1, 1);
        double tx = bx, ty = p.y - 1;
        for (int t = 0; t < h; t++) {
            const double f = t / h;
            tx = bx + lean * f * f * h * 0.3; ty = p.y - 1 - t;
            d.px(tx, ty, pal[f < 0.25 ? 0 : f < 0.55 ? 1 : f < 0.8 ? 2 : 3]);
        }
        if (season == 1 || season == 2) {
            const Pal2 head = season == 2 ? Pal2{"#c99a3a", "#e0b74e"} : Pal2{"#d6b04a", "#b88f33"};
            const int hl = rng.irange(4, 7);
            for (int k = 0; k < hl; k++) {
                d.px(tx + (k % 2 ? 1 : 0), ty - k, head[size_t(k % 2)]);
                if (k > 0 && k < hl - 1) d.px(tx - 1 + (k % 2 ? 1 : 0), ty - k, head[size_t((k + 1) % 2)]);
            }
        }
    }
}

void drawFlower(Draw& d, Rng& rng, const Plant& p, int season, bool mild) {
    const std::string kind = p.flower.empty() ? std::string("daisy") : p.flower;
    const FlowerCol col = flowerCol(kind);
    const bool dead = season == 3 && !mild;
    const Pal3& stemPal = dead ? DEAD : STEM;
    const bool low = kind == "clover";
    double hr;
    if (low) hr = rng.range(4, 7);
    else if (kind == "goldenrod" || kind == "foxglove" || kind == "lavender") hr = rng.range(16, 30);
    else hr = rng.range(10, 22);
    const double h = js::round(hr * p.size);
    const double sway = rng.range(-0.5, 0.5);
    double hx = p.x, hy = p.y - 1;
    for (int t = 0; t < h; t++) {
        hx = p.x + sway * t * t / h * 0.3; hy = p.y - 1 - t;
        d.px(hx, hy, stemPal[t < h * 0.5 ? 0 : 1]);
        if (!dead && (t == js::round(h * 0.3) || t == js::round(h * 0.55))) {
            const int s = t == js::round(h * 0.3) ? -1 : 1;
            d.px(hx + s, hy, stemPal[2]); d.px(hx + s * 2, hy - 1, stemPal[2]);
        }
    }
    if (dead) return;
    bool blooming;
    if (season == 0) blooming = rng.chance(0.7);
    else if (season == 1) blooming = true;
    else if (season == 3) blooming = false;
    else blooming = rng.chance(0.25);
    if (!blooming) {
        if (season == 2 || (season == 3 && mild)) { d.px(hx, hy - 1, "#7d6136"); d.px(hx, hy - 2, "#8f7243"); }
        return;
    }
    const char* pa = col.petal[0];
    const char* pb = col.petal[1];
    if (kind == "goldenrod" || kind == "lavender" || kind == "foxglove") {
        const double top = js::round(h * (kind == "foxglove" ? 0.45 : 0.4));
        for (int t = 0; t < top; t++) {
            const double yy = hy + t, xx = p.x + sway * (h - t) * (h - t) / h * 0.3;
            const int spread = kind == "goldenrod" ? int(js::round(2 * (t / top))) + 1 : 1;
            for (int s = -spread; s <= spread; s++) {
                if (rng.chance(kind == "goldenrod" ? 0.55 : 0.7)) {
                    const char* c = rng.chance(0.6) ? pa : pb;
                    d.px(xx + s, yy, c);
                }
            }
        }
        return;
    }
    if (kind == "clover") {
        d.px(hx, hy - 1, pa); d.px(hx - 1, hy - 1, pb); d.px(hx + 1, hy - 1, pb); d.px(hx, hy - 2, pa); d.px(hx, hy, pb);
        return;
    }
    const bool big = p.size > 0.95;
    d.px(hx, hy - 1, col.center);
    if (kind == "poppy" || kind == "hibiscus") {
        d.px(hx - 1, hy - 1, pa); d.px(hx + 1, hy - 1, pa); d.px(hx - 1, hy - 2, pa); d.px(hx + 1, hy - 2, pa);
        d.px(hx - 2, hy - 2, pb); d.px(hx + 2, hy - 2, pb); d.px(hx, hy, pb);
        if (big) { d.px(hx - 2, hy - 3, pa); d.px(hx + 2, hy - 3, pa); }
        return;
    }
    // daisy-like star
    const int r = big ? 2 : 1;
    for (int k = 1; k <= r; k++) {
        d.px(hx - k, hy - 1, pa); d.px(hx + k, hy - 1, pa); d.px(hx, hy - 1 - k, pa); d.px(hx, hy - 1 + k, pb);
    }
    d.px(hx - 1, hy - 2, pb); d.px(hx + 1, hy - 2, pb); d.px(hx - 1, hy, pb); d.px(hx + 1, hy, pb);
    if (big) d.px(hx + 1, hy - 1, col.center);
}

void drawBush(Draw& d, Rng& rng, const Plant& p, int season, bool mild) {
    const double r0 = rng.range(5, 9) * p.size;
    const int n = rng.irange(4, 7);
    const bool bare = season == 3 && !mild;
    const double cx0 = p.x, cy0 = p.y - r0 * 0.9;
    if (bare) {
        for (int b = 0; b < 6; b++) {
            const double a = -PI / 2 + rng.range(-1.1, 1.1);
            const double len = r0 * rng.range(0.8, 1.5);
            d.line(p.x, p.y - 1, p.x + std::cos(a) * len, p.y - 1 + std::sin(a) * len, BARK[2]);
        }
        return;
    }
    const Pal4& pal = leafPal(season, mild, rng);
    std::vector<Blob> blobs;
    for (int b = 0; b < n; b++) {
        const double bx = cx0 + rng.range(-r0, r0) * 0.9;
        const double by = cy0 - rng.range(-0.2, 0.6) * r0;
        const double br = rng.range(r0 * 0.5, r0 * 0.85);
        blobs.push_back({bx, by, br});
    }
    sortBlobsDesc(blobs);
    for (const auto& [bx, by, br] : blobs) d.blob(bx, std::min(by, p.y - br * 0.6), br, pal, rng, 0, cx0, cy0, r0 * 1.3);
    // berries / blossoms
    if (season == 1 || season == 2) {
        const int k = rng.irange(5, 12);
        for (int b = 0; b < k; b++) {
            const Blob bl = rng.pick(blobs);
            const double x = bl[0] + rng.range(-bl[2], bl[2]) * 0.7;
            const double y = std::min(bl[1], p.y - bl[2] * 0.6) + rng.range(-bl[2], bl[2]) * 0.6;
            d.px(x, y, "#c42f3b"); d.px(x + 1, y, "#a3222e"); d.px(x, y - 1, "#e2646b");
        }
    } else if (season == 0) {
        const int k = rng.irange(6, 14);
        for (int b = 0; b < k; b++) {
            const Blob bl = rng.pick(blobs);
            const double x = bl[0] + rng.range(-bl[2], bl[2]) * 0.7;
            const double y = std::min(bl[1], p.y - bl[2] * 0.6) + rng.range(-bl[2], bl[2]) * 0.6;
            const char* c = rng.chance(0.5) ? "#f4e9ef" : "#e8a6c0";
            d.px(x, y, c);
        }
    }
}

void drawTrunk(Draw& d, Rng& rng, double x, double y0, double y1, double w, const Pal4& pal) {
    const double h = y0 - y1;
    for (int t = 0; t <= h; t++) {
        const double yy = y0 - t;
        const int ww = int(std::max(2.0, js::round(w - (t / h) * (w * 0.4)))) + (t < 2 ? 2 : 0);
        const double xs = js::round(x - ww / 2.0);
        for (int k = 0; k < ww; k++) {
            const char* c;
            if (k == 0) c = pal[0];
            else if (k == ww - 1) c = pal[1];
            else c = rng.chance(0.15) ? pal[1] : pal[size_t(2 + (k == 1 ? 1 : 0))];
            d.px(xs + k, yy, c);
        }
    }
}

void branchSkeleton(Draw& d, Rng& rng, double x, double y, double ang, double len, int depth, const char* col) {
    const double x2 = x + std::cos(ang) * len, y2 = y + std::sin(ang) * len;
    d.line(x, y, x2, y2, col, depth > 2 ? 2 : 1);
    if (depth <= 0) return;
    const int k = rng.irange(2, 3);
    for (int i = 0; i < k; i++) {
        const double na = ang + rng.range(-0.7, 0.7);
        const double nl = len * rng.range(0.55, 0.75);
        branchSkeleton(d, rng, x2, y2, na, nl, depth - 1, col);
    }
}

void drawTree(Draw& d, Rng& rng, const Plant& p, int season, bool mild) {
    const std::string kind = p.tree.empty() ? std::string("apple") : p.tree;
    const double H = rng.range(58, 104) * p.size;
    const double R = rng.range(17, 27) * p.size;
    const double w = js::round(rng.range(3, 5) * p.size + 0.5);
    const double cx = p.x + rng.range(-3, 3), cy = p.y - H + R * 0.9;
    const Pal4& bark = kind == "birch" ? BIRCH : BARK;
    const bool bare = season == 3 && !mild;
    drawTrunk(d, rng, p.x, p.y - 1, js::round(cy + R * 0.3), w, bark);
    if (kind == "birch") {
        for (int t = 0; t < H * 0.7; t += rng.irange(3, 6)) {
            const int dx = rng.irange(-1, 1);
            d.px(p.x + dx, p.y - 2 - t, "#2b2522");
        }
    }
    // branches
    const int nb = rng.irange(3, 5);
    for (int b = 0; b < nb; b++) {
        const double by = p.y - 1 - (H - R) * rng.range(0.55, 0.95);
        const int sg = rng.sign();
        const double a = -PI / 2 + sg * rng.range(0.4, 1.1);
        const double len = R * rng.range(0.5, 0.8);
        branchSkeleton(d, rng, p.x, by, a, len, bare ? 3 : 1, bark[1]);
    }
    if (bare) return;
    const Pal4& pal = leafPal(season, mild, rng);
    const int n = rng.irange(9, 15);
    std::vector<Blob> blobs;
    for (int b = 0; b < n; b++) {
        const double a = rng.range(0, PI * 2), rr = std::sqrt(rng.next());
        const double bx = cx + std::cos(a) * rr * R * 1.05;
        const double by = cy + std::sin(a) * rr * R * 0.7;
        const double br = rng.range(R * 0.33, R * 0.58);
        blobs.push_back({bx, by, br});
    }
    sortBlobsDesc(blobs);
    for (const auto& [bx, by, br] : blobs) {
        const Pal4& bp = (season == 2 && rng.chance(0.35)) ? leafPal(2, mild, rng) : pal;
        d.blob(bx, by, br, bp, rng, 0, cx, cy, R);
    }
    // fruit / blossom
    if (kind != "birch") {
        const Pal3 fruitCol = kind == "fig" ? Pal3{"#5e2852", "#7d3a6e", "#9a5a8a"}
                            : kind == "oak" ? Pal3{"#5f4024", "#7a5530", "#93693e"}
                                            : Pal3{"#a8222e", "#c8323c", "#ea7072"};
        if (season == 1 || season == 2) {
            const int k = rng.irange(7, 16);
            for (int f = 0; f < k; f++) {
                const Blob bl = rng.pick(blobs);
                const double x = js::round(bl[0] + rng.range(-bl[2], bl[2]) * 0.75);
                const double y = js::round(bl[1] + rng.range(-bl[2], bl[2]) * 0.6);
                d.px(x, y, fruitCol[1]); d.px(x + 1, y, fruitCol[0]); d.px(x, y + 1, fruitCol[0]); d.px(x + 1, y + 1, fruitCol[0]);
                d.px(x, y, fruitCol[2]);
            }
        } else if (season == 0 && kind == "apple") {
            const int k = rng.irange(20, 40);
            for (int f = 0; f < k; f++) {
                const Blob bl = rng.pick(blobs);
                const double x = bl[0] + rng.range(-bl[2], bl[2]) * 0.8;
                const double y = bl[1] + rng.range(-bl[2], bl[2]) * 0.7;
                const char* c = rng.chance(0.5) ? "#fbeef2" : "#f2bfd0";
                d.px(x, y, c);
            }
        }
    }
}

void drawPine(Draw& d, Rng& rng, const Plant& p, int season, bool mild) {
    const double H = rng.range(62, 110) * p.size;
    const double maxW = rng.range(11, 17) * p.size;
    drawTrunk(d, rng, p.x, p.y - 1, p.y - H * 0.3, 3, BARK);
    const double crownTop = p.y - H, crownBot = p.y - H * 0.22;
    const int tiers = rng.irange(5, 8);
    const double th = (crownBot - crownTop) / tiers;
    const bool snow = season == 3 && !mild;
    for (int t = 0; t < tiers; t++) {
        const double ty0 = crownTop + t * th * 0.92, ty1 = ty0 + th * 1.35;
        const double wmax = maxW * (0.3 + 0.7 * (t + 1) / tiers);
        for (int y = int(std::floor(ty0)); y <= ty1; y++) {
            const double f = (y - ty0) / (ty1 - ty0);
            const double hw = std::max(1.0, wmax * f + rng.range(-0.8, 0.8));
            for (int x = int(js::round(p.x - hw)); x <= p.x + hw; x++) {
                const double side = (x - p.x) / (hw + 0.01);
                const double l = 0.55 - side * 0.3 - f * 0.25 + rng.range(-0.15, 0.15);
                const char* c = PINE[l < 0.3 ? 0 : l < 0.5 ? 1 : l < 0.68 ? 2 : 3];
                if (snow && f < 0.25 && rng.chance(0.75)) c = rng.chance(0.5) ? "#eef3f7" : "#dfe8ef";
                d.px(x, y, c);
            }
        }
    }
    // cones
    if (season == 2 || season == 3) {
        for (int k = 0; k < 6; k++) {
            const double x = p.x + rng.range(-maxW, maxW) * 0.6;
            const double y = rng.range(crownTop + 10, crownBot);
            d.px(x, y, "#6b4a2a");
        }
    }
}

void drawAcacia(Draw& d, Rng& rng, const Plant& p, int season) {
    const double H = rng.range(45, 70) * p.size;
    const double top = p.y - H;
    drawTrunk(d, rng, p.x, p.y - 1, top + H * 0.45, 3, BARK);
    const int forks = rng.irange(2, 3);
    for (int f = 0; f < forks; f++) {
        const double tx = p.x + (f - (forks - 1) / 2.0) * rng.range(10, 18) * p.size;
        d.line(p.x, top + H * 0.45, tx, top + 6, BARK[2], 2);
    }
    const double rx = rng.range(26, 38) * p.size, ry = rng.range(6, 9);
    const double cx = p.x, cy = top + 3;
    const Pal4& pal = season == 3 ? OLIVE : ACACIA;
    for (int y = int(std::floor(cy - ry)); y <= cy + ry * 0.6; y++) {
        for (int x = int(std::floor(cx - rx)); x <= cx + rx; x++) {
            const double dx = (x - cx) / rx, dy = (y - cy) / ry;
            if (dx * dx + dy * dy > 1 + rng.range(-0.15, 0.1)) continue;
            const double l = 0.55 - dy * 0.35 - dx * 0.1 + rng.range(-0.2, 0.2);
            d.px(x, y, pal[l < 0.3 ? 0 : l < 0.5 ? 1 : l < 0.7 ? 2 : 3]);
        }
    }
    if (season == 0) {
        for (int k = 0; k < 20; k++) {
            const double x = cx + rng.range(-rx, rx) * 0.9;
            const double y = cy + rng.range(-ry, ry * 0.4);
            d.px(x, y, "#f1d34a");
        }
    }
}

void drawOlive(Draw& d, Rng& rng, const Plant& p, int season) {
    const double H = rng.range(38, 58) * p.size, R = rng.range(15, 22) * p.size;
    const double cx = p.x + rng.range(-4, 4), cy = p.y - H + R * 0.8;
    // gnarled trunk
    double x = p.x;
    for (int t = 0; t < H - R * 0.6; t++) {
        x += rng.range(-0.6, 0.6);
        for (int k = -2; k <= 2; k++) {
            int idx;
            if (k == -2) idx = 0;
            else if (k == 2) idx = 1;
            else idx = 2 + (rng.chance(0.3) ? 1 : 0);
            d.px(x + k, p.y - 1 - t, BARK[size_t(idx)]);
        }
    }
    std::vector<Blob> blobs;
    for (int b = 0; b < rng.irange(8, 12); b++) {   // JS re-rolls the bound every iteration
        const double a = rng.range(0, PI * 2), rr = std::sqrt(rng.next());
        const double bx = cx + std::cos(a) * rr * R * 1.1;
        const double by = cy + std::sin(a) * rr * R * 0.6;
        const double br = rng.range(R * 0.3, R * 0.5);
        blobs.push_back({bx, by, br});
    }
    sortBlobsDesc(blobs);
    for (const auto& [bx, by, br] : blobs) d.blob(bx, by, br, OLIVE, rng, 0, cx, cy, R);
    if (season == 2 || season == 3) {
        for (int k = 0; k < 14; k++) {
            const Blob bl = rng.pick(blobs);
            const double px = bl[0] + rng.range(-bl[2], bl[2]) * 0.7;
            const double py = bl[1] + rng.range(-bl[2], bl[2]) * 0.5;
            d.px(px, py, "#2a2333");
        }
    }
}

double jsSign(double v) { return v > 0 ? 1.0 : (v < 0 ? -1.0 : v); }

void drawPalm(Draw& d, Rng& rng, const Plant& p, int /*season*/) {
    const double H = rng.range(60, 95) * p.size;
    const double lean = rng.range(-0.25, 0.25);
    double tx = p.x, ty = p.y - 1;
    for (int t = 0; t < H; t++) {
        tx = p.x + lean * t * t / H * 0.5; ty = p.y - 1 - t;
        const bool ring = (t % 4) == 0;
        d.px(tx - 1, ty, ring ? "#5a4632" : "#6e573e"); d.px(tx, ty, ring ? "#6e573e" : "#87704f"); d.px(tx + 1, ty, "#5a4632");
    }
    const int fronds = rng.irange(7, 10);
    for (int f = 0; f < fronds; f++) {
        const double a = -PI / 2 + (double(f) / (fronds - 1) - 0.5) * PI * 1.5 + rng.range(-0.15, 0.15);
        const double len = rng.range(18, 30) * p.size;
        double x = tx, y = ty, ang = a;
        for (int s = 0; s < len; s++) {
            ang += 0.035 * jsSign(std::cos(a));
            x += std::cos(ang); y += std::sin(ang) + s / len * 0.6;
            d.px(x, y, s < len * 0.5 ? "#2f6a2e" : "#3e7f34");
            if (s % 2 == 0 && s > 2) { d.px(x, y + 1, "#4f903c"); d.px(x, y + 2, "#62a246"); }
        }
    }
    for (int k = 0; k < rng.irange(2, 5); k++) {   // JS re-rolls the bound every iteration
        const int dx = rng.irange(-2, 2);
        const int dy = rng.irange(0, 1);
        d.px(tx + dx, ty + 2 + dy, "#6b4a22");
    }
}

void drawSucculent(Draw& d, Rng& rng, const Plant& p, int season) {
    const int n = rng.irange(7, 11);
    const double L = rng.range(6, 13) * p.size;
    for (int k = 0; k < n; k++) {
        const double a = -PI / 2 + (double(k) / (n - 1) - 0.5) * PI * 0.95 + rng.range(-0.1, 0.1);
        const double len = L * rng.range(0.7, 1.1) * (1 - std::fabs(std::cos(a)) * 0.35);
        for (int s = 0; s < len; s++) {
            const double x = p.x + std::cos(a) * s, y = p.y - 1 + std::sin(a) * s;
            d.px(x, y, SUCC[s < len * 0.3 ? 1 : s < len * 0.8 ? 2 : 0]);
            if (s < len * 0.5) d.px(x + 1, y, SUCC[3]);
        }
    }
    if (season == 1 && p.size > 1.0) {
        const double h = L * 2.2;
        for (int t = 0; t < h; t++) d.px(p.x, p.y - 2 - t, t > h * 0.7 ? "#e9c84a" : "#6d7a3a");
    }
}

void drawCactus(Draw& d, Rng& rng, const Plant& p, int season) {
    const double h = js::round(rng.range(12, 30) * p.size);
    const int w = 2;
    for (int t = 0; t < h; t++) {
        for (int k = -w; k <= w; k++) {
            const char* c = k == -w ? CACT[3] : k == w ? CACT[0] : (k == 0 ? CACT[2] : CACT[1]);
            d.px(p.x + k, p.y - 1 - t, (t == h - 1 && std::abs(k) == w) ? CACT[1] : c);
        }
    }
    const int arms = rng.irange(0, 2);
    for (int a = 0; a < arms; a++) {
        const int s = a == 0 ? -1 : 1;
        const double ay = p.y - 1 - js::round(h * rng.range(0.35, 0.6));
        const int al = rng.irange(3, 5);
        const int ah = rng.irange(4, 8);
        for (int k = 1; k <= al; k++) { d.px(p.x + s * (w + k), ay, CACT[1]); d.px(p.x + s * (w + k), ay - 1, CACT[2]); }
        for (int t = 0; t < ah; t++) { d.px(p.x + s * (w + al), ay - t, CACT[2]); d.px(p.x + s * (w + al + 1), ay - t, CACT[0]); }
    }
    for (int k = 0; k < h / 2; k++) {
        const int dx = rng.irange(-w - 1, w + 1);
        const int dy = rng.irange(0, int(h));
        d.px(p.x + dx, p.y - 1 - dy, "#d8d3b0");
    }
    if (season == 1) { d.px(p.x, p.y - 1 - h, "#e0434f"); d.px(p.x - 1, p.y - h, "#e0434f"); d.px(p.x + 1, p.y - h, "#f2c94a"); }
}

void drawFern(Draw& d, Rng& rng, const Plant& p, int season, bool mild) {
    const Pal3& pal = season == 3 && !mild ? DEAD : season == 2 && !mild ? FERN_AUTUMN : FERN_GREEN;
    const int n = rng.irange(4, 7);
    for (int f = 0; f < n; f++) {
        const int dir = f % 2 ? 1 : -1;
        const double len = rng.range(8, 16) * p.size;
        double x = p.x, y = p.y - 1, ang = -PI / 2 + dir * rng.range(0.1, 0.7);
        for (int s = 0; s < len; s++) {
            ang += dir * 0.09;
            x += std::cos(ang); y += std::sin(ang);
            d.px(x, y, pal[0]);
            if (s > 1 && s % 2 == 0) { d.px(x - std::sin(ang), y + std::cos(ang), pal[1]); d.px(x + std::sin(ang), y - std::cos(ang), pal[2]); }
        }
    }
}

} // namespace

void Plants::render(int season) {
    std::fill(flora.begin(), flora.end(), 0u);
    for (auto& p : list) {
        if (!p.alive) continue;
        Rng rng(std::array<uint32_t, 4>{p.seed, 1, 2, 3});
        Draw d(flora, world);
        switch (p.kind) {
            case PlantKind::Grass: drawGrass(d, rng, p, season, mildWinter); break;
            case PlantKind::TallGrass: drawTallGrass(d, rng, p, season, mildWinter); break;
            case PlantKind::Flower: drawFlower(d, rng, p, season, mildWinter); break;
            case PlantKind::Bush: drawBush(d, rng, p, season, mildWinter); break;
            case PlantKind::Tree: drawTree(d, rng, p, season, mildWinter); break;
            case PlantKind::Pine: drawPine(d, rng, p, season, mildWinter); break;
            case PlantKind::Acacia: drawAcacia(d, rng, p, season); break;
            case PlantKind::Olive: drawOlive(d, rng, p, season); break;
            case PlantKind::Palm: drawPalm(d, rng, p, season); break;
            case PlantKind::Succulent: drawSucculent(d, rng, p, season); break;
            case PlantKind::Cactus: drawCactus(d, rng, p, season); break;
            case PlantKind::Fern: drawFern(d, rng, p, season, mildWinter); break;
            default: break;
        }
        p.bounds = d.bounds();
        p.hasBounds = true;
    }
    drawnSeason = season;
    dirty = false;
}

} // namespace ant
