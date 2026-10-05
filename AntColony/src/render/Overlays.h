#pragma once
// Things drawn over the finished scene in screen space (port of render.js drawOverlays):
// the queen's soft royal glow and her bobbing pixel crown. M4 adds creature name tags + HP bars.
#include "render/Camera.h"
#include "render/Draw2D.h"

namespace ant {

class Colony;
class WorldView;

class Overlays {
public:
    void draw(sf::RenderTarget& t, const Camera& cam, const WorldView& view, const Colony* col, double now, double uiScale);

private:
    draw::Batch batch_;
};

} // namespace ant
