#pragma once
// Windows Open / Save As dialogs for importing and exporting .antsave files.
#include <filesystem>
#include <optional>
#include <string>

#include "render/Sfml.h"

namespace ant::dialog {

std::optional<std::filesystem::path> openSave(sf::WindowHandle owner);
std::optional<std::filesystem::path> saveAs(sf::WindowHandle owner, const std::wstring& defaultName);

} // namespace ant::dialog
