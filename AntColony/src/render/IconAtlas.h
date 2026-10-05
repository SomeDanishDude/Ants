#pragma once
// All pixel icons in one texture (nearest filtering); drawn as textured quads by id.
#include <filesystem>
#include <map>
#include <string>

#include "gfx/IconArt.h"
#include "render/Sfml.h"

namespace ant {

class IconAtlas {
public:
    bool build();
    // Appends a quad for icon `id` at (x, y) with side `size` pixels to `va` (Triangles, uses texture()).
    void add(sf::VertexArray& va, const std::string& id, float x, float y, float size, sf::Color tint = sf::Color::White) const;
    const sf::Texture& texture() const { return tex_; }
    bool ok() const { return ok_; }
    // Saves every icon as a labelled sheet (for review).
    bool saveSheet(const std::filesystem::path& path, const sf::Font* font, int scale = 4) const;

private:
    static constexpr int COLS = 8;
    sf::Texture tex_;
    std::map<std::string, sf::Vector2i> cell_;
    bool ok_ = false;
};

} // namespace ant
