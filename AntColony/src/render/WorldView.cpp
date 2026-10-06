#include "render/WorldView.h"

#include <algorithm>
#include <cmath>

#include "core/Color.h"
#include "core/JsMath.h"
#include "core/Parallel.h"
#include "sim/Materials.h"
#include "sim/World.h"

namespace ant {

WorldView::WorldView() : lut_(buildColorLUT()) {}

void WorldView::begin(const World& world, const std::vector<uint32_t>& flora, const Camera& cam, int64_t tick) {
    const int W = world.W, H = world.H;
    const double z = cam.zoom, cw = cam.screenW, ch = cam.screenH;
    const int nx0 = int(std::floor(cam.x - cw / z / 2)), ny0 = int(std::floor(cam.y - ch / z / 2));
    const int nvw = int(std::ceil(cw / z)) + 2, nvh = int(std::ceil(ch / z)) + 2;
    if (nvw != vw || nvh != vh || buf.empty()) {
        vw = nvw; vh = nvh;
        buf.assign(size_t(vw) * size_t(vh), 0);
        texOk_ = tex_.resize({unsigned(vw), unsigned(vh)});
        tex_.setSmooth(false);
    }
    x0 = nx0; y0 = ny0;
    const uint32_t* lut = lut_.data();
    // raw pointers: through the Grid/vector objects every store into buf would force their data
    // pointers to be reloaded (the compiler can't rule out aliasing)
    const uint8_t* const mat = world.mat.data();
    const uint8_t* const sub = world.sub.data();
    const uint8_t* const moist = world.moist.data();
    const uint8_t* const shade = world.shade.data();
    const uint8_t* const bg = world.bg.data();
    const uint8_t* const flags = world.flags.data();
    const float* const pher = world.pher.data();
    const uint32_t* const floraP = flora.data();
    uint32_t* const out = buf.data();
    const double base = world.surfBase;
    const int tickShift = int(tick >> 4);
    const bool showPlan = show.plan, showMoist = show.moisture, showPher = show.pher, tagged = tags;
    const auto& soil = MP.soil; const auto& moistHold = MP.moistHold;

    // rows only read the world, so bands of rows are built on all cores
    constexpr int BAND = 16;
    parallel::forEach((vh + BAND - 1) / BAND, [&](int band) {
    for (int yy = band * BAND; yy < std::min(vh, (band + 1) * BAND); yy++) {
        size_t o = size_t(yy) * size_t(vw);
        const int y = y0 + yy;
        if (y < 0 || y >= H) { std::fill_n(out + o, vw, 0u); continue; }
        const int dl = y <= base ? 0 : std::min(7, int(js::toInt32((y - base) * 9 / (H - base))));
        const ptrdiff_t row = ptrdiff_t(y) * W;
        for (int xx = 0; xx < vw; xx++, o++) {
            const int x = x0 + xx;
            if (x < 0 || x >= W) { out[o] = 0; continue; }
            const ptrdiff_t i = row + x;
            const uint8_t m = mat[i];
            uint32_t c;
            if (m == M::AIR) {
                if (bg[i]) c = lut[lutIndex(Vis::TUNNEL, shade[i] >> 6, 0, 0, dl)];
                else c = floraP[i];
            } else {
                const int vis = (m == M::LOOSE || m == M::FOOD) ? visualId(m, sub[i]) : m;
                int sh = shade[i] >> 6;
                const int mo = moistHold[m] ? moist[i] >> 5 : 0;
                int rim = 0;
                uint32_t tag = 0xff000000u;
                if (soil[m] || m == M::ROOT) {
                    if ((mat[i - 1] == M::AIR && bg[i - 1]) || (mat[i + 1] == M::AIR && bg[i + 1]) ||
                        (mat[i - W] == M::AIR && bg[i - W]) || (mat[i + W] == M::AIR && bg[i + W])) rim = 1;
                    if (tagged && soil[m] && y > 0 && mat[i - W] == M::AIR && !bg[i - W] && moist[i] > 150) tag = TAG_WET;
                } else if (m == M::WATER) {
                    if (tagged) tag = TAG_WATER;
                    sh = ((shade[i] >> 6) + (((x >> 2) + tickShift + (y >> 1)) >> 3)) & 3;
                    if (y > 0 && mat[i - W] == M::AIR) {
                        sh = 3;
                        if (tagged) tag = TAG_SURFACE;
                    }
                }
                c = lut[lutIndex(vis, sh, mo, rim, dl)];
                if (showPlan && (flags[i] & Flag::PLAN) && ((x + y) & 1)) c = blendU32(c, 0xffffffffu, 0.45);
                if (showMoist && moistHold[m]) c = blendU32(c, 0xffd06020u, moist[i] / 255.0 * 0.85);
                c = (c & 0x00ffffffu) | tag;
            }
            if (showPlan && m == M::AIR && (flags[i] & Flag::PLAN) && bg[i] && ((x + y) & 3) == 0) c = blendU32(c, 0xffffffffu, 0.12);
            if (showPher && pher[i] > 0.02f) c = blendU32(c ? c : 0xff000000u, 0xff40e060u, std::min(0.8, double(pher[i])));
            out[o] = c;
        }
    }
    });
}

// Canvas 'source-atop' fill of rgba(14,20,52,a): only opaque pixels are tinted. The web version
// filled a polygon along the ground line; here each pixel gets the polygon's coverage.
static inline uint32_t tint(uint32_t c, double a) {
    const double ia = 1 - a;
    const int r = int(js::round((c & 255) * ia + 14 * a));
    const int g = int(js::round(((c >> 8) & 255) * ia + 20 * a));
    const int b = int(js::round(((c >> 16) & 255) * ia + 52 * a));
    return (c & 0xff000000u) | (uint32_t(b) << 16) | (uint32_t(g) << 8) | uint32_t(r);
}

void WorldView::nightTint(const World& world, double dark) {
    const int W = world.W;
    auto edge = [&](int xx, double off) {   // polygon vertex at view x = xx
        const int x = int(js::clamp(x0 + xx, 0, W - 1));
        return world.surf[size_t(x)] - y0 + off;
    };
    // pixels wholly above the ground line all get the full `dark`: table it per channel
    std::array<uint8_t, 256> tr, tg, tb;
    for (int v = 0; v < 256; v++) {
        const uint32_t t = tint(uint32_t(v) | (uint32_t(v) << 8) | (uint32_t(v) << 16), dark);
        tr[size_t(v)] = uint8_t(t); tg[size_t(v)] = uint8_t(t >> 8); tb[size_t(v)] = uint8_t(t >> 16);
    }
    uint32_t* const px = buf.data();
    for (int xx = 0; xx < vw; xx++) {
        // boundary under the pixel centre (vertices sit on pixel edges xx and xx+1)
        const double b1 = (edge(xx, 2) + edge(xx + 1, 2)) * 0.5;
        const double b2 = (edge(xx, 7) + edge(xx + 1, 7)) * 0.5;
        const int yEnd = std::min(vh, int(std::ceil(b2)) + 1);
        // rows with yy + 1 <= b1 have full coverage above the line and none in the band
        const int yFull = std::clamp(int(std::floor(b1)), 0, yEnd);
        for (int yy = 0; yy < yFull; yy++) {
            uint32_t& c = px[size_t(yy) * size_t(vw) + size_t(xx)];
            if (!(c >> 24)) continue;
            c = (c & 0xff000000u) | (uint32_t(tb[(c >> 16) & 255]) << 16) | (uint32_t(tg[(c >> 8) & 255]) << 8) | tr[c & 255];
        }
        for (int yy = yFull; yy < yEnd; yy++) {
            uint32_t& c = px[size_t(yy) * size_t(vw) + size_t(xx)];
            if (!(c >> 24)) continue;
            const double covTop = js::clamp(b1 - yy, 0, 1);                                   // above the ground line
            const double covBand = js::clamp(std::min(yy + 1.0, b2) - std::max(double(yy), b1), 0, 1); // soft fade band
            const double a = dark * covTop + dark * 0.35 * covBand;
            if (a > 0.0005) c = tint(c, a);
        }
    }
}

// The ground line under each view column's centre, as the night tint's polygon has it (mean of the
// vertices on the column's edges), in half rows offset by 4096 rows: R + G·256.
void WorldView::buildGround(const World& world) {
    const int W = world.W;
    if (ground_.getSize().x != unsigned(vw)) {
        if (!ground_.resize({unsigned(vw), 1u})) return;
        ground_.setSmooth(false);
    }
    groundBuf_.resize(size_t(vw));
    const int16_t* const surf = world.surf.data();
    for (int xx = 0; xx < vw; xx++) {
        const int a = surf[std::clamp(x0 + xx, 0, W - 1)], b = surf[std::clamp(x0 + xx + 1, 0, W - 1)];
        const int e = std::clamp(a + b - 2 * y0 + 8192, 0, 65535);
        groundBuf_[size_t(xx)] = 0xff000000u | uint32_t(e);
    }
    ground_.update(reinterpret_cast<const std::uint8_t*>(groundBuf_.data()));
}

void WorldView::end(const World& world, double daylight, double cloud, bool cpuTint) {
    if (cpuTint) {
        const double dark = (1 - daylight) * 0.62 + cloud * 0.12;
        if (dark > 0.02) nightTint(world, dark);
    } else {
        buildGround(world);
    }
    if (texOk_) tex_.update(reinterpret_cast<const std::uint8_t*>(buf.data()));
}

void WorldView::draw(sf::RenderTarget& t, const Camera& cam, const sf::Shader* shader) const {
    if (!texOk_ || vw <= 0) return;
    const double z = cam.zoom;
    const double ox = (x0 - cam.left()) * z, oy = (y0 - cam.top()) * z;
    sf::Sprite s(tex_);
    s.setPosition({float(js::round(ox)), float(js::round(oy))});
    s.setScale({float(js::round(vw * z) / vw), float(js::round(vh * z) / vh)});
    sf::RenderStates st;
    st.shader = shader;
    t.draw(s, st);
}

} // namespace ant
