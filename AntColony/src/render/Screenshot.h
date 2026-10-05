#pragma once
// PNG capture of an off-screen target or of the window's current contents.
#include <filesystem>

#include "render/Sfml.h"

namespace ant {

bool savePng(const sf::RenderTexture& rt, const std::filesystem::path& path);
bool saveWindowPng(const sf::RenderWindow& window, const std::filesystem::path& path);

} // namespace ant
