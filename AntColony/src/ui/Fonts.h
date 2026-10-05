#pragma once
// Windows system fonts with a fallback chain: serif = Georgia > Palatino > Times New Roman,
// sans = Segoe UI > Arial. Not bundled with the game. Bold/italic faces fall back to the regular
// face of the same family when missing.
#include <array>
#include <filesystem>
#include <string>

#include "render/Sfml.h"

namespace ant::ui {

enum class Face : uint8_t { Sans, SansBold, SansSemi, SansItalic, Serif, SerifBold, SerifItalic, Arial, Count };

class Fonts {
public:
    bool load();                        // false only if no font at all could be opened
    const sf::Font& face(Face f) const { return fonts_[size_t(f)]; }
    const sf::Font& serif() const { return face(Face::Serif); }
    const sf::Font& sans() const { return face(Face::Sans); }
    const sf::Font& sansBold() const { return face(Face::SansBold); }
    // hhea ascent and descent per em: CSS "normal" line height = round(asc*size) + round(desc*size).
    float ascent(Face f) const { return ascent_[size_t(f)]; }
    float descent(Face f) const { return descent_[size_t(f)]; }
    std::string describe() const;       // which files were picked (for the log)

private:
    std::array<sf::Font, size_t(Face::Count)> fonts_;
    std::array<std::filesystem::path, size_t(Face::Count)> files_;
    std::array<float, size_t(Face::Count)> ascent_{}, descent_{};
};

} // namespace ant::ui
