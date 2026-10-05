// Main menu (main.js buildMenu/showMenu): Continue saved colony, Play this world / Roll another,
// New world settings (seed, biome, species, start, season), Import save, Back to game.
#include <algorithm>
#include <cmath>
#include <format>

#include "app/Game.h"
#include "core/Rng.h"
#include "sim/Data.h"
#include "sim/Sim.h"
#include "ui/GameUi.h"

namespace ant::ui {

namespace {
// Greedy word wrap (for centred text).
std::vector<std::string> wrapLines(const Painter& p, const TextStyle& st, const std::string& text, float maxW) {
    std::vector<std::string> lines;
    std::string line;
    size_t i = 0;
    while (i <= text.size()) {
        const size_t e = std::min(text.find(' ', i), text.size());
        const std::string word = text.substr(i, e - i);
        const std::string trial = line.empty() ? word : line + " " + word;
        if (!line.empty() && p.width(st, trial) > maxW) { lines.push_back(line); line = word; }
        else line = trial;
        i = e + 1;
    }
    if (!line.empty()) lines.push_back(line);
    return lines;
}
} // namespace

void GameUi::menu() {
    ui_.layer(Layer::Menu);
    const Rect screen{0, 0, ui_.viewW, ui_.viewH};
    ui_.region("menu", screen);   // the overlay takes every click
    p_.radialGradient(screen, theme::rgba(10, 12, 20, 0.15f), theme::rgba(10, 12, 20, 0.6f));

    Sim* sim = game_.sim();
    const auto& info = game_.continueInfo();
    const bool demo = game_.demo() && sim;
    const TextStyle titleSt{Face::Serif, 46, theme::greenDark, 8}, subSt{Face::SerifItalic, 14, theme::muted};
    const TextStyle infoSt{Face::Sans, 12, theme::muted}, footSt{Face::Sans, 11, theme::muted};
    const TextStyle sumSt{Face::Serif, 15, theme::ink}, labelSt{Face::Sans, 13, theme::muted};
    const float cardW = std::min(460.f, ui_.viewW * 0.94f), innerW = cardW - 68 - 2;
    const auto subLines = wrapLines(p_, subSt, "a living ant farm — random worlds, real physics, true randomness", innerW);
    const float subH = 16.f * float(subLines.size());
    // option lists
    std::vector<std::string> biomes{"Random"}, biomeIcons{"dice"}, species{"Random (fits the biome)"}, speciesIcons{"dice"};
    for (const auto& b : ant::biomes()) { biomes.push_back(b.name); biomeIcons.push_back(""); }
    for (const auto& s : speciesList()) { species.push_back(s.name + " (" + s.latin + ")"); speciesIcons.push_back(""); }
    const std::vector<std::string> starts{"Young colony (queen + ~18 workers)", "Lone founding queen (hard)"};
    const std::vector<std::string> seasons{"Random (spring or summer)", "Spring", "Summer", "Autumn", "Winter"};
    const std::vector<std::string> seasonIcons{"dice", "", "", "", ""};

    // height of the card (block flow with collapsing margins, like the CSS)
    const float contH = info ? 43.f + 6 + 16 : 0.f;
    const float hereH = demo ? 43.f + 6 + 16 + 6 + 24 : 0.f;
    const float formH = form_.open ? 10.f + 27 + 8 + 29 * 4 + 8 * 4 + 6 + 43 : 0.f;
    const float detailsH = 1 + 10 + 17 + formH;
    float h = 26 + 52 + 2 + subH + 18;
    float mb = 0;
    if (info) { h += contH; mb = 12; }
    if (demo) { h += std::max(mb, 0.f) + hereH; mb = 12; }
    h += std::max(mb, 6.f) + detailsH + 12 + 24 + 12 + 15 + 18 + 2;
    const Rect card{std::round(ui_.viewW / 2 - cardW / 2), std::round(ui_.viewH / 2 - h / 2), cardW, h};
    ui_.region("menuCard", card);
    const bool busy = game_.busy();
    const float a0 = p_.alpha;
    if (busy) p_.alpha = a0 * 0.6f;
    p_.shadow(card, 10, 10, 40, theme::rgba(0, 0, 0, 0.45f));
    p_.box(card, 10, theme::card, theme::cardLine);
    const float x = card.x + 35, cx = card.x + card.w / 2;
    float y = card.y + 1 + 26;
    p_.text(titleSt, std::round(cx - p_.width(titleSt, "ANT COLONY") / 2), y, "ANT COLONY", 52);
    y += 52 + 2;
    for (size_t k = 0; k < subLines.size(); k++)
        p_.text(subSt, std::round(cx - p_.width(subSt, subLines[k]) / 2), y + 16.f * float(k), subLines[k], 16);
    y += subH + 18;
    const bool live = !busy;
    mb = 0;
    if (info) {
        const std::string label = "Continue saved colony";
        const float bw = Context::buttonWidth(p_, label, Btn::Big, "continue");
        const Rect b{std::round(cx - bw / 2), y, bw, 43};
        if (ui_.button(makeId("m-continue"), b, label, Btn::Big, false, false, false, "continue") && live) game_.continueSave();
        const std::string t = std::format("Day {} · {} ants · {} · {}", info->day, info->ants, info->species, info->biome);
        p_.text(infoSt, std::round(cx - p_.width(infoSt, t) / 2), y + 43 + 6, t, 16);
        y += contH;
        mb = 12;
    }
    if (demo) {
        y += mb;
        const std::string label = "Play this world";
        const float bw = Context::buttonWidth(p_, label, Btn::Big, "play");
        const Rect b{std::round(cx - bw / 2), y, bw, 43};
        if (ui_.button(makeId("m-play"), b, label, Btn::Big, false, false, true, "play") && live) { game_.playThisWorld(); p_.alpha = a0; return; }
        const std::string t = std::format("{} · {} · seed {}", sim->biome->name, sim->species->name, sim->seed);
        p_.text(infoSt, std::round(cx - p_.width(infoSt, t) / 2), y + 49, t, 16);
        const std::string roll = "Roll another random world";
        const float rw = Context::buttonWidth(p_, roll, Btn::Small, "dice");
        if (ui_.button(makeId("m-roll"), {std::round(cx - rw / 2), y + 71, rw, 24}, roll, Btn::Small, false, false, false, "dice") && live) game_.rollAnother();
        y += hereH;
        mb = 12;
    }
    // New world settings
    y += std::max(mb, 6.f);
    p_.rect({x, y, innerW, 1}, theme::cardLine);
    y += 1 + 10;
    {
        const std::string s = "New world settings";
        const float sw = p_.width(sumSt, s) + 18;
        const Rect sr{std::round(cx - sw / 2), y, sw, 17};
        // disclosure triangle
        const float tx = sr.x + 2, ty = y + 9;
        if (form_.open) p_.polygon({{tx, ty - 3}, {tx + 9, ty - 3}, {tx + 4.5f, ty + 3}}, theme::ink);
        else p_.polygon({{tx + 1, ty - 5}, {tx + 7, ty}, {tx + 1, ty + 5}}, theme::ink);
        p_.text(sumSt, sr.x + 18, y, s, 17);
        if (ui_.clicked(makeId("m-details"), sr) && live) form_.open = !form_.open;
        y += 17;
    }
    if (form_.open) {
        y += 10;
        auto label = [&](const char* text, float rowY, float rowH) { p_.text(labelSt, x, rowY + (rowH - 17) / 2, text, 17); };
        const float fx = x + 98, fw = innerW - 98;
        label("Seed", y, 27);
        ui_.textField(makeId("m-seed"), {fx, y, fw - 6 - 35, 27}, form_.seed, "random", 24);
        if (ui_.button(makeId("m-dice"), {fx + fw - 35, y + 1.5f, 35, 24}, "", Btn::Small, false, false, false, "dice")) form_.seed = randomSeed();
        y += 27 + 8;
        label("Biome", y, 29);
        ui_.select(makeId("m-biome"), {fx, y, fw, 29}, form_.biome, biomes, biomeIcons);
        y += 29 + 8;
        label("Ant species", y, 29);
        ui_.select(makeId("m-species"), {fx, y, fw, 29}, form_.species, species, speciesIcons);
        y += 29 + 8;
        label("Start", y, 29);
        ui_.select(makeId("m-start"), {fx, y, fw, 29}, form_.start, starts);
        y += 29 + 8;
        label("Season", y, 29);
        ui_.select(makeId("m-season"), {fx, y, fw, 29}, form_.season, seasons, seasonIcons);
        y += 29 + 8 + 6;
        if (ui_.button(makeId("m-generate"), {x, y, innerW, 43}, "Generate world", Btn::Big, false, false, false, "globe") && live) {
            SimOptions o;
            std::string seed = form_.seed;
            seed.erase(0, seed.find_first_not_of(" \t"));
            seed.erase(seed.find_last_not_of(" \t") + 1);
            o.seed = seed;
            if (form_.biome > 0) o.biome = ant::biomes()[size_t(form_.biome - 1)].key;
            if (form_.species > 0) o.species = speciesList()[size_t(form_.species - 1)].key;
            o.start = form_.start == 1 ? "founding" : "young";
            if (form_.season > 0) o.startSeason = form_.season - 1;
            game_.generateWorld(o);
        }
        y += 43;
    }
    y += 12;
    {
        const std::string imp = "Import save", back = "Back to game (Esc)";
        const float iw = Context::buttonWidth(p_, imp, Btn::Small, "import");
        const float bw = demo ? 0 : Context::buttonWidth(p_, back, Btn::Small);
        const float rowW = iw + (demo ? 0 : 6 + bw);
        float bx = std::round(cx - rowW / 2);
        if (ui_.button(makeId("m-import"), {bx, y, iw, 24}, imp, Btn::Small, false, false, false, "import") && live) game_.importSave();
        bx += iw + 6;
        if (!demo && ui_.button(makeId("m-back"), {bx, y, bw, 24}, back, Btn::Small) && live) game_.hideMenu();
        y += 24;
    }
    y += 12;
    const std::string tip = "Tip: press H in game to hide the HUD for clean recordings.";
    p_.text(footSt, std::round(cx - p_.width(footSt, tip) / 2), y, tip, 15);
    p_.alpha = a0;
}

} // namespace ant::ui
