#pragma once
// Well-known folders. User data lives in %APPDATA%\AntColony (saves, settings.json, logs\).
#include <filesystem>

namespace ant::paths {

std::filesystem::path appData();       // %APPDATA%\AntColony (created on first use)
std::filesystem::path logs();          // %APPDATA%\AntColony\logs
std::filesystem::path windowsFonts();  // C:\Windows\Fonts
std::filesystem::path exeDir();        // folder containing AntColony.exe

} // namespace ant::paths
