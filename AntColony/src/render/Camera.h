#pragma once
// World camera: centre (x, y) in cells and zoom in screen pixels per cell (port of render.js camera).
// Screen coordinates are physical window pixels (the window is DPI-aware, so no devicePixelRatio).
#include <array>
#include <vector>

namespace ant {

class Camera {
public:
    double x = 0, y = 0, zoom = 3;
    int screenW = 1280, screenH = 720;
    int worldW = 0, worldH = 0;

    static const std::vector<double>& zoomLevels();   // 1 .. 16

    void setScreen(int w, int h) { screenW = w; screenH = h; clamp(); }
    void setWorld(int w, int h) { worldW = w; worldH = h; clamp(); }
    void clamp();
    double fitZoom() const;               // smallest zoom where the world still covers the window
    std::vector<double> levels() const;
    void zoomAt(double sx, double sy, int dir);
    std::array<double, 2> screenToWorld(double sx, double sy) const;
    std::array<double, 2> worldToScreen(double wx, double wy) const;
    // Initial view: young nest fills a good part of the screen, ground line ~30% from the top.
    void frameStart(double focusX, double surfBase);
    double left() const { return x - screenW / zoom / 2; }
    double top() const { return y - screenH / zoom / 2; }
};

} // namespace ant
