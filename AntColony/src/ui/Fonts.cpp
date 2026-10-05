#include "ui/Fonts.h"

#include <initializer_list>
#include <utility>

#include "platform/Paths.h"

namespace ant::ui {

namespace {

std::filesystem::path openFirst(sf::Font& font, std::initializer_list<const wchar_t*> files) {
    const auto dir = paths::windowsFonts();
    for (const wchar_t* f : files) {
        const auto p = dir / f;
        std::error_code ec;
        if (std::filesystem::exists(p, ec) && font.openFromFile(p)) return p;
    }
    return {};
}

// hhea ascender / descender per em of the system fonts (what Chromium uses for line-height: normal)
std::pair<float, float> metricsFor(const std::filesystem::path& p) {
    const std::wstring n = p.filename().wstring();
    if (n.rfind(L"segoe", 0) == 0 || n.rfind(L"segui", 0) == 0) return {2210.f / 2048, 514.f / 2048};
    if (n.rfind(L"georgia", 0) == 0) return {1878.f / 2048, 449.f / 2048};
    if (n.rfind(L"arial", 0) == 0) return {1854.f / 2048, 434.f / 2048};
    if (n.rfind(L"times", 0) == 0) return {1825.f / 2048, 443.f / 2048};
    return {0.95f, 0.25f};
}

} // namespace

bool Fonts::load() {
    auto& F = fonts_;
    auto& P = files_;
    auto I = [](Face f) { return size_t(f); };
    P[I(Face::Serif)] = openFirst(F[I(Face::Serif)], {L"georgia.ttf", L"pala.ttf", L"times.ttf", L"arial.ttf"});
    P[I(Face::Sans)] = openFirst(F[I(Face::Sans)], {L"segoeui.ttf", L"arial.ttf", L"tahoma.ttf"});
    P[I(Face::SansBold)] = openFirst(F[I(Face::SansBold)], {L"segoeuib.ttf", L"arialbd.ttf"});
    P[I(Face::SansSemi)] = openFirst(F[I(Face::SansSemi)], {L"seguisb.ttf", L"segoeuib.ttf", L"arialbd.ttf"});
    P[I(Face::SansItalic)] = openFirst(F[I(Face::SansItalic)], {L"segoeuii.ttf", L"ariali.ttf"});
    P[I(Face::SerifBold)] = openFirst(F[I(Face::SerifBold)], {L"georgiab.ttf", L"palab.ttf", L"timesbd.ttf"});
    P[I(Face::SerifItalic)] = openFirst(F[I(Face::SerifItalic)], {L"georgiai.ttf", L"palai.ttf", L"timesi.ttf"});
    P[I(Face::Arial)] = openFirst(F[I(Face::Arial)], {L"arial.ttf", L"segoeui.ttf"});
    // Any family that failed borrows one that worked.
    if (P[I(Face::Serif)].empty() && !P[I(Face::Sans)].empty()) { P[I(Face::Serif)] = P[I(Face::Sans)]; (void)F[I(Face::Serif)].openFromFile(P[I(Face::Sans)]); }
    if (P[I(Face::Sans)].empty() && !P[I(Face::Serif)].empty()) { P[I(Face::Sans)] = P[I(Face::Serif)]; (void)F[I(Face::Sans)].openFromFile(P[I(Face::Serif)]); }
    auto borrow = [&](Face f, Face from) {
        if (P[I(f)].empty() && !P[I(from)].empty()) { P[I(f)] = P[I(from)]; (void)F[I(f)].openFromFile(P[I(from)]); }
    };
    borrow(Face::SansBold, Face::Sans);
    borrow(Face::SansSemi, Face::SansBold);
    borrow(Face::SansItalic, Face::Sans);
    borrow(Face::SerifBold, Face::Serif);
    borrow(Face::SerifItalic, Face::Serif);
    borrow(Face::Arial, Face::Sans);
    for (size_t k = 0; k < F.size(); k++) { const auto m = metricsFor(P[k]); ascent_[k] = m.first; descent_[k] = m.second; }
    return !P[I(Face::Serif)].empty();
}

std::string Fonts::describe() const {
    static const char* N[] = {"sans", "sansBold", "sansSemi", "sansItalic", "serif", "serifBold", "serifItalic", "arial"};
    std::string s;
    for (size_t k = 0; k < files_.size(); k++) s += std::string(k ? " " : "") + N[k] + "=" + files_[k].filename().string();
    return s;
}

} // namespace ant::ui
