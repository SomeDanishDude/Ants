#pragma once
// Small Windows helpers for the game window: DPI scale, remembering placement, borderless
// fullscreen (F11) and the minimized state.
#include "render/Sfml.h"

namespace ant {
struct WindowState;
}

namespace ant::win32 {

float dpiScale(sf::WindowHandle h);                       // 1.0 at 96 DPI
void applyPlacement(sf::WindowHandle h, const WindowState& s);   // restore size/position/maximized (fullscreen separately)
void readPlacement(sf::WindowHandle h, WindowState& s);   // current restored rect + maximized (not while fullscreen)
void setBorderlessFullscreen(sf::WindowHandle h, bool on);
bool isMinimized(sf::WindowHandle h);
void setAppIcon(sf::WindowHandle h);                      // the exe's icon resource for the title bar / taskbar

} // namespace ant::win32
