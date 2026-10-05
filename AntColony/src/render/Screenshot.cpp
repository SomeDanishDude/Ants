#include "render/Screenshot.h"

namespace ant {

bool savePng(const sf::RenderTexture& rt, const std::filesystem::path& path) {
    const sf::Image img = rt.getTexture().copyToImage();
    return img.saveToFile(path);
}

bool saveWindowPng(const sf::RenderWindow& window, const std::filesystem::path& path) {
    sf::Texture tex;
    if (!tex.resize(window.getSize())) return false;
    tex.update(window);
    return tex.copyToImage().saveToFile(path);
}

} // namespace ant
