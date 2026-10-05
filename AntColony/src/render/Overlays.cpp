#include "render/Overlays.h"

#include <algorithm>
#include <cmath>

#include "core/JsMath.h"
#include "render/WorldView.h"
#include "sim/Colony.h"

namespace ant {

void Overlays::draw(sf::RenderTarget& t, const Camera& cam, const WorldView& view, const Colony* col, double now, double dpr) {
    batch_.clear();
    const double z = cam.zoom, left = cam.left(), top = cam.top();
    auto sx = [&](double wx) { return (wx - left) * z; };
    auto sy = [&](double wy) { return (wy - top) * z; };
    const Ant* q = col ? col->queen : nullptr;
    if (q && q->alive && view.inView(q->x, q->y, 20)) {
        const double x = sx(q->x + 0.5), y = sy(q->y + 0.5);
        // soft royal glow
        const double gr = std::max(26 * dpr, z * 7) * (1 + std::sin(now * 2) * 0.08);
        batch_.radial(float(x), float(y), 0.f, float(gr), draw::rgba8(255, 214, 110, 0.32), draw::rgba8(255, 214, 110, 0));
        // pixel crown, bobbing above her
        const double p = std::max(2 * dpr, js::round(z * 0.55));
        const double cy = y - std::max(16 * dpr, z * 5) + std::sin(now * 3) * p * 0.6;
        static const char* CROWN[5] = {"#..#..#", "##.#.##", "#######", "#r#b#r#", "#######"};
        const double cx0 = x - 3.5 * p;
        for (int r = 0; r < 5; r++) {
            for (int c = 0; c < 7; c++) {
                const char ch = CROWN[r][c];
                if (ch == '.') continue;
                const sf::Color col2 = ch == 'r' ? draw::hex("#d6403a") : ch == 'b' ? draw::hex("#4f8fe0")
                                       : (r == 0 || c == 0) ? draw::hex("#ffe28a") : r == 4 ? draw::hex("#b8860f") : draw::hex("#f2c23c");
                batch_.rect(float(js::round(cx0 + c * p)), float(js::round(cy + r * p)), float(p), float(p), col2);
            }
        }
    }
    // M4: creature name tags and health bars
    batch_.draw(t);
}

} // namespace ant
