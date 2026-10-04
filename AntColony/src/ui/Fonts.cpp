#include "ui/Fonts.h"

#include <initializer_list>

#include "platform/Paths.h"

namespace ant::ui {

static std::filesystem::path openFirst(sf::Font& font, std::initializer_list<const wchar_t*> files) {
    const auto dir = paths::windowsFonts();
    for (const wchar_t* f : files) {
        const auto p = dir / f;
        std::error_code ec;
        if (std::filesystem::exists(p, ec) && font.openFromFile(p)) return p;
    }
    return {};
}

bool Fonts::load() {
    serifFile_ = openFirst(serif_, {L"georgia.ttf", L"pala.ttf", L"times.ttf", L"arial.ttf"});
    sansFile_ = openFirst(sans_, {L"segoeui.ttf", L"arial.ttf", L"tahoma.ttf"});
    sansBoldFile_ = openFirst(sansBold_, {L"segoeuib.ttf", L"arialbd.ttf", L"segoeui.ttf", L"arial.ttf"});
    // Any family that failed borrows one that worked.
    if (serifFile_.empty() && !sansFile_.empty()) { serifFile_ = sansFile_; (void)serif_.openFromFile(sansFile_); }
    if (sansFile_.empty() && !serifFile_.empty()) { sansFile_ = serifFile_; (void)sans_.openFromFile(serifFile_); }
    if (sansBoldFile_.empty() && !sansFile_.empty()) { sansBoldFile_ = sansFile_; (void)sansBold_.openFromFile(sansFile_); }
    return !serifFile_.empty();
}

std::string Fonts::describe() const {
    return "serif=" + serifFile_.filename().string() + " sans=" + sansFile_.filename().string() +
           " sansBold=" + sansBoldFile_.filename().string();
}

} // namespace ant::ui
