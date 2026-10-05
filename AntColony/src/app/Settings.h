#pragma once
// %APPDATA%\AntColony\settings.json: the window's last placement and fullscreen state, and the
// player's preferences.
#include <string>

namespace ant {

struct WindowState {
    bool valid = false;           // false on the first run: start maximized
    int x = 0, y = 0, w = 1600, h = 900;   // restored (non-maximized) placement, screen pixels
    bool maximized = true;
    bool fullscreen = false;
};

struct Settings {
    WindowState window;
    bool slowOnEvents = true;     // drop to 2x when something big happens
    bool showFps = false;

    static Settings load();
    void save() const;
};

} // namespace ant
