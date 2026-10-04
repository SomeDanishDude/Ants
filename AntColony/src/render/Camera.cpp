#include "render/Camera.h"

#include <algorithm>
#include <cmath>

#include "core/JsMath.h"

namespace ant {

const std::vector<double>& Camera::zoomLevels() {
    static const std::vector<double> z = {1, 1.5, 2, 2.5, 3, 4, 5, 6, 8, 10, 12, 16};
    return z;
}

double Camera::fitZoom() const {
    if (worldW <= 0 || worldH <= 0) return 1;
    return std::max(double(screenW) / worldW, double(screenH) / worldH);
}

void Camera::clamp() {
    if (worldW <= 0) return;
    const double fit = fitZoom();
    if (zoom < fit) zoom = std::ceil(fit * 1000) / 1000;
    const double hw = screenW / zoom / 2, hh = screenH / zoom / 2;
    x = worldW <= hw * 2 ? worldW / 2.0 : js::clamp(x, hw, worldW - hw);
    y = worldH <= hh * 2 ? worldH / 2.0 : js::clamp(y, hh, worldH - hh);
}

std::vector<double> Camera::levels() const {
    const double fit = fitZoom();
    std::vector<double> out{std::ceil(fit * 1000) / 1000};
    for (double z : zoomLevels()) if (z > fit + 0.05) out.push_back(z);
    return out;
}

void Camera::zoomAt(double sx, double sy, int dir) {
    const auto zl = levels();
    int idx = -1;
    for (size_t k = 0; k < zl.size(); k++) if (zl[k] == zoom) { idx = int(k); break; }
    if (idx < 0) {
        for (size_t k = 0; k < zl.size(); k++) if (zl[k] >= zoom) { idx = int(k); break; }
    }
    const int n = int(js::clamp(idx + dir, 0, double(zl.size()) - 1));
    if (n == idx) return;
    const auto w = screenToWorld(sx, sy);
    zoom = zl[size_t(n)];
    // keep the point under the cursor fixed
    x = w[0] - (sx - screenW / 2.0) / zoom;
    y = w[1] - (sy - screenH / 2.0) / zoom;
    clamp();
}

std::array<double, 2> Camera::screenToWorld(double sx, double sy) const {
    return {x + (sx - screenW / 2.0) / zoom, y + (sy - screenH / 2.0) / zoom};
}

std::array<double, 2> Camera::worldToScreen(double wx, double wy) const {
    return {(wx - x) * zoom + screenW / 2.0, (wy - y) * zoom + screenH / 2.0};
}

void Camera::frameStart(double focusX, double surfBase) {
    const double want = screenH / 250.0;
    double best = 3;
    for (double z : zoomLevels()) if (std::fabs(z - want) < std::fabs(best - want)) best = z;
    zoom = best;
    const double vh = screenH / zoom;
    x = focusX;
    y = surfBase - vh * 0.3 + vh / 2;
    clamp();
}

} // namespace ant
