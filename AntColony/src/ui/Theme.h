#pragma once
// Colours and sizes of the web version's stylesheet (style.css). Sizes are CSS pixels; the UI
// multiplies them by the window's DPI scale.
#include "render/Sfml.h"

namespace ant::ui::theme {

inline sf::Color rgba(int r, int g, int b, float a = 1.f) { return sf::Color(uint8_t(r), uint8_t(g), uint8_t(b), uint8_t(a * 255.f + 0.5f)); }
inline sf::Color hex(uint32_t rgb, float a = 1.f) { return rgba(int(rgb >> 16) & 255, int(rgb >> 8) & 255, int(rgb) & 255, a); }

// :root
inline const sf::Color card = rgba(246, 239, 226, 0.94f);
inline const sf::Color cardLine = hex(0xd8c9ab);
inline const sf::Color ink = hex(0x3b3026);
inline const sf::Color muted = hex(0x7d6e5c);
inline const sf::Color green = hex(0x2f6b3f);
inline const sf::Color greenDark = hex(0x1f4d2c);
inline const sf::Color gold = hex(0xe3c26b);
inline const sf::Color bad = hex(0xb5473a);
inline const sf::Color dark = rgba(22, 19, 15, 0.82f);
inline const sf::Color cream = hex(0xf6efe2);        // text on green buttons

// buttons
inline const sf::Color btnBg = hex(0xefe5d2);
inline const sf::Color btnHover = hex(0xf7eedf);
inline const sf::Color btnLine = hex(0xcdbb98);
inline const sf::Color primaryHover = hex(0x377a49);

// dark widgets (toolbar, notices, tooltip)
inline const sf::Color darkText = hex(0xeadfca);
inline const sf::Color darkLabel = hex(0xa8987f);
inline const sf::Color darkKey = hex(0x9c8c74);
inline const sf::Color darkSep = hex(0x4b4237);
inline const sf::Color noteBg = rgba(22, 19, 15, 0.72f);
inline const sf::Color noteHover = rgba(40, 34, 26, 0.92f);
inline const sf::Color noteText = hex(0xf1e8d6);
inline const sf::Color noteInfo = hex(0xc9b38a);
inline const sf::Color noteGood = hex(0x7fb069);
inline const sf::Color noteBad = hex(0xe0705f);
inline const sf::Color tipBg = rgba(22, 19, 15, 0.88f);
inline const sf::Color chipBg = rgba(255, 255, 255, 0.06f);
inline const sf::Color chipLine = hex(0x5a4f42);
inline const sf::Color chipOn = rgba(227, 194, 107, 0.25f);

// panel
inline const sf::Color tabBar = hex(0xefe4cf);
inline const sf::Color accent = hex(0xb07a4a);        // tab underline, nest bar
inline const sf::Color barBg = hex(0xe5d9c3);
inline const sf::Color upgBg = hex(0xf8f2e6);
inline const sf::Color inputBg = hex(0xfbf7ee);

} // namespace ant::ui::theme
