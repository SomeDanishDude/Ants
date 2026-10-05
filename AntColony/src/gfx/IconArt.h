#pragma once
// Hand-made 16x16 pixel icons (replace the web version's emoji). Defined as ASCII art in
// IconArt.cpp with a shared palette; rasterised to packed 0xAABBGGRR pixels (0 = transparent).
#include <cstdint>
#include <string>
#include <vector>

namespace ant {

constexpr int ICON_SIZE = 16;

struct IconImage {
    std::string id;
    std::vector<uint32_t> px;   // ICON_SIZE * ICON_SIZE
};

const std::vector<std::string>& iconIds();          // every icon, in sheet order
bool iconExists(const std::string& id);
IconImage iconImage(const std::string& id);         // unknown ids give the "dot" icon
bool iconIsGlyph(const std::string& id);           // all white: drawn tinted with the text colour
std::vector<std::string> iconProblems();            // malformed rows / unknown colour chars (tests)

} // namespace ant
