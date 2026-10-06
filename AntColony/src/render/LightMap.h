#pragma once
// G2: the underground light (render/LightField) as a world-sized texture for the lighting shader.
// Only the area that changed is uploaded.
#include <cstdint>
#include <vector>

#include "render/LightField.h"
#include "render/Sfml.h"

namespace ant {

class LightMap {
public:
    void update(const World& world, const Nest* nest);
    void reset() { field_.reset(); }   // a new world: rebuild everything on the next update
    const sf::Texture& texture() const { return tex_; }
    const LightField& field() const { return field_; }
    bool ok() const { return ok_; }

private:
    LightField field_;
    sf::Texture tex_;
    bool ok_ = false;
    std::vector<uint32_t> upload_;
};

} // namespace ant
