#pragma once
// Floating, fading event markers anchored to world positions (port of render.js drawMarkers):
// a pin down to the spot and a pill with the event's pixel icon and a short label. Neighbouring
// markers stack instead of overlapping.
#include <string>
#include <vector>

#include "render/Camera.h"
#include "render/Draw2D.h"
#include "sim/SimEvents.h"

namespace ant {

class IconAtlas;
namespace ui { class Fonts; }

class Markers {
public:
    void add(const ChronicleEntry& e, const std::string& label);
    void clear() { list_.clear(); }
    void draw(sf::RenderTarget& t, const Camera& cam, const IconAtlas& icons, const ui::Fonts* fonts, double dpr);

private:
    struct Marker { double x = 0, y = 0; std::string icon, label; StoryKind kind = StoryKind::Info; int t = 420, T = 420; };
    std::vector<Marker> list_;
};

} // namespace ant
