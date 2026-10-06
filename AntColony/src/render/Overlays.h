#pragma once
// Things drawn over the finished scene in screen space (port of render.js drawOverlays):
// the queen's soft royal glow and her bobbing pixel crown, creature name tags and health bars.
#include "render/Camera.h"
#include "render/Draw2D.h"

namespace ant {

class Colony;
class Creatures;
class WorldView;
namespace ui { class Fonts; }

class Overlays {
public:
    void draw(sf::RenderTarget& t, const Camera& cam, const WorldView& view, const Colony* col, const Creatures* cr, double now,
              double uiScale, const ui::Fonts* fonts);
    // G3: the crown into the bloom's emissive image
    void drawEmissive(sf::RenderTarget& t, const Camera& cam, const WorldView& view, const Colony* col, double now, double uiScale);

private:
    void crown(double x, double y, double z, double now, double dpr, double shine);
    draw::Batch batch_;
};

} // namespace ant
