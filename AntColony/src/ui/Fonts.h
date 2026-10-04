#pragma once
// Windows system fonts with a fallback chain: serif = Georgia > Palatino > Times New Roman,
// sans = Segoe UI > Arial. Not bundled with the game.
#include <filesystem>
#include <string>

#include "render/Sfml.h"

namespace ant::ui {

class Fonts {
public:
    bool load();                        // false only if no font at all could be opened
    const sf::Font& serif() const { return serif_; }
    const sf::Font& sans() const { return sans_; }
    const sf::Font& sansBold() const { return sansBold_; }
    std::string describe() const;       // which files were picked (for the log)

private:
    sf::Font serif_, sans_, sansBold_;
    std::filesystem::path serifFile_, sansFile_, sansBoldFile_;
};

} // namespace ant::ui
