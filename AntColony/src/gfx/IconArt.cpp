#include "gfx/IconArt.h"

#include <algorithm>
#include <array>
#include <map>

#include "core/Color.h"

namespace ant {

namespace {

// Shared palette. '.' is transparent.
const std::map<char, const char*>& palette() {
    static const std::map<char, const char*> P = {
        {'k', "#1c1510"},  // outline
        {'w', "#f6efe2"},  // white
        {'g', "#cfc8bc"},  // light grey
        {'G', "#8f887d"},  // grey
        {'d', "#55504a"},  // dark grey
        {'y', "#f6d04d"},  // yellow
        {'Y', "#c08a12"},  // dark gold
        {'o', "#ec8f3a"},  // orange
        {'r', "#d84a3c"},  // red
        {'R', "#8c2a20"},  // dark red
        {'p', "#ef9a9a"},  // pink
        {'b', "#5b9be6"},  // blue
        {'B', "#2f5fa8"},  // dark blue
        {'c', "#a8dcf5"},  // light blue
        {'n', "#9a6434"},  // brown
        {'N', "#5e3a1c"},  // dark brown
        {'t', "#e2bf86"},  // tan
        {'s', "#f0d9a4"},  // sand
        {'l', "#84c450"},  // green
        {'L', "#3f7f2c"},  // dark green
    };
    return P;
}

struct Def { const char* id; std::array<const char*, 16> rows; };

const std::vector<Def>& defs() {
    static const std::vector<Def> D = {
        {"dot", {"................", "................", "................", "................", "................", "......kkkk......",
                 ".....kwwwwk.....", ".....kwwwwk.....", ".....kwwwgk.....", ".....kwwggk.....", "......kkkk......", "................",
                 "................", "................", "................", "................"}},
        {"lightning", {"..........kkkk..", ".........kyyyk..", "........kyyyk...", ".......kyyyk....", "......kyyyk.....", ".....kyyyykkkk..",
                       "....kyyyyyyyyk..", "....kkkkkyyyk...", "........kyyk....", ".......kyyk.....", "......kyyk......", "......kyk.......",
                       ".....kyk........", ".....kk.........", "................", "................"}},
        {"queen", {"................", "................", "................", "................", "..k....kk....k..", ".kyk..kyyk..kyk.",
                   ".kyyk.kyyk.kyyk.", ".kyyykyyyykyyyk.", ".kyyyyyyyyyyyyk.", ".kyyryyybyyyryk.", ".kyyyyyyyyyyyyk.", ".kYYYYYYYYYYYYk.",
                   "..kkkkkkkkkkkk..", "................", "................", "................"}},
        {"upgrade", {"................", ".......kk.......", "......kllk......", ".....kllllk.....", "....kllllllk....", "...kllllllllk...",
                     "..kkkkllllkkkk..", ".....kllllk.....", ".....kllllk.....", ".....kllllk.....", ".....kLLLLk.....", ".....kLLLLk.....",
                     ".....kkkkkk.....", "................", "................", "................"}},
        {"barrier", {"................", "................", "................", "................", ".kkkkkkkkkkkkkk.", ".kwwrrwwrrwwrrk.",
                     ".kwrrwwrrwwrrwk.", ".krrwwrrwwrrwwk.", ".kkkkkkkkkkkkkk.", "...kGk....kGk...", "...kGk....kGk...", "...kGk....kGk...",
                     "..kkGkk..kkGkk..", "..kdddk..kdddk..", "..kkkkk..kkkkk..", "................"}},
        {"door", {"................", ".....kkkkkk.....", "....knnnnnnk....", "...knnNnnNnnk...", "...knnNnnNnnk...", "...knnNnnNnnk...",
                  "...knnNnnNnnk...", "...knnNnnNnyk...", "...knnNnnNnnk...", "...knnNnnNnnk...", "...knnNnnNnnk...", "...knnNnnNnnk...",
                  "..kkkkkkkkkkkk..", "..kGGGGGGGGGGk..", "..kkkkkkkkkkkk..", "................"}},
        {"grave", {"................", ".....kkkkkk.....", "....kggggggk....", "...kggggggggk...", "...kgggddgggk...", "...kgggddgggk...",
                   "...kgddddddgk...", "...kgggddgggk...", "...kgggddgggk...", "...kgggddgggk...", "...kggggggggk...", "...kgGGGGGGgk...",
                   "..kkkkkkkkkkkk..", "..kLlLLlLLlLLk..", "..kkkkkkkkkkkk..", "................"}},
        {"wings", {"................", "................", ".kkkk......kkkk.", "kccwwk....kwwcck", "kcccwwk..kwwccck", "kccccwwkkwwcccck",
                   ".kccccwkkwcccck.", "..kcccckkcccck..", "...kkkkddkkkk...", "......kddk......", "......kddk......", ".......kk.......",
                   "................", "................", "................", "................"}},
        {"food", {"................", "................", "...........kk...", "..........kwwk..", ".........kwwwk..", "....kkkkkkwwk...",
                  "...knnnnnkkk....", "..knnttnnnk.....", "..kntnnnnnk.....", "..knnnnnnnk.....", "..knnnnnnk......", "...knnnnk.......",
                  "....kkkk........", "................", "................", "................"}},
        {"worm", {"................", "................", "................", "................", "................", "................",
                  "....kkk.........", "...kpppk....kkk.", "..kppkppk..kpppk", ".kppk.kppkkppkk.", ".kpk...kpppppk..", "..k.....kkkkk...",
                  "................", "................", "................", "................"}},
        {"swords", {"................", ".kk..........kk.", "kggk........kggk", ".kggk......kggk.", "..kggk....kggk..", "...kggk..kggk...",
                    "....kggkkggk....", ".....kggggk.....", ".....kggggk.....", "....kggkkggk....", "..kkkgk..kgkkk..", "..kYYk....kYYk..",
                    ".kYYk......kYYk.", ".kkk........kkk.", "................", "................"}},
        {"spider", {"................", "..G..........G..", "...G..G..G..G...", "....G..GG..G....", ".GG..kknnkk..GG.", "...GGknnnnkGG...",
                    "......knnk......", "...GGknnnnkGG...", ".GG..knnnnk..GG.", "....GknrrnkG....", "...G..kNNk..G...", "..G...kNNk...G..",
                    ".......kk.......", "................", "................", "................"}},
        {"centipede", {"................", "................", "................", "................", "................", "...............k",
                       "..k.k.k.k.k.k..k", ".koRoRoRoRoRokk.", ".kRoRoRoRoRoRNNk", "..k.k.k.k.k.k.k.", "................", "................",
                       "................", "................", "................", "................"}},
        {"mole", {"................", "................", "................", "................", "....kkkkkk......", "..kkGGGGGGkk....",
                  ".kGGddddddGGk...", "kGddddddddddGkk.", "kdddddddddddkppk", "kddddddddddddkk.", ".kdddddddddddk..", "..kkwwkkkwwkk...",
                  "................", "................", "................", "................"}},
        {"beetle", {"................", "................", "......kkkk......", ".k...kddddk...k.", "..k.kkkkkkkk.k..", "...kNnnnnnnNk...",
                    ".kkNnnnkknnnNkk.", "..kNntnkknnnNk..", "..kNnnnkknnnNk..", ".kkNnnnkknnnNkk.", "..kNnnnkknnnNk..", "...kNnnkknnNk...",
                    ".k..kkkkkkkk..k.", "................", "................", "................"}},
        {"caterpillar", {"................", "................", "................", "................", "................", "...........kkk..",
                         "..kkkkkkkkkLLLk.", ".kllllllllkLwLk.", ".klLlLlLlLlkLLk.", ".kllllllllllkk..", "..kkkkkkkkkk....", "..k.k.k.k.k.....",
                         "................", "................", "................", "................"}},
        {"fly", {"................", "................", "................", "................", "..kkk......kkk..", ".kcwck....kcwck.",
                 ".kcccck..kcccck.", "..kccckkkkccck..", "...kkkddddkkk...", "....kddddddk....", "...kdrddddrdk...", "....kddddddk....",
                 ".....kddddk.....", "......kkkk......", "................", "................"}},
        {"moth", {"................", "................", "................", "................", ".kkk........kkk.", "kttnk......knttk",
                  "kttttk....kttttk", "kttnttkddkttnttk", ".kttttkddkttttk.", "..kttkkddkkttk..", "..knnk.dd.knnk..", "...kk..kk..kk...",
                  "................", "................", "................", "................"}},
        {"cricket", {"................", "................", "................", ".k..............", "..k.............", "...kkkk.........",
                     "..kLlwLk.....k..", "..kllllkkkkkkLk.", "...kllllllllllLk", "....kkLLLLLLkkk.", ".....k..k..k.kk.", "....k..k..k...k.",
                     "................", "................", "................", "................"}},
        {"apple", {"................", "........kk......", ".......kNk.kk...", "....kkkkkklLk...", "...krrrrkrrkk...", "..krwrrrrrrrrk..",
                   "..krwrrrrrrrrk..", "..krrrrrrrrrrk..", "..krrrrrrrrrrk..", "..krrrrrrrrrRk..", "...krrrrrrrRk...", "...kRrrrrrrRk...",
                   "....kRRkkRRk....", ".....kk..kk.....", "................", "................"}},
        {"fire", {"................", ".......k........", "......kok.......", "......koyk......", ".....kooyk......", "....koooyok.k...",
                  "...koooyyokkok..", "..kooooyyyooook.", "..kooooyyyyoook.", "..koooyyyyyyook.", "..kooyyywwyyook.", "..korywwwwyyrok.",
                  "...kooywwyyook..", "....kkoooookk...", "......kkkkk.....", "................"}},
        {"desert", {"................", "................", "...........kkk..", "..........kyyyk.", "..........kyyyk.", "...........kkk..",
                    "................", "................", "......kkkkk.....", "....kkssssskk...", "..kkssssssssskk.", ".kssssstttsssssk",
                    "kssttttttttttssk", "kttttttttttttttk", "kkkkkkkkkkkkkkkk", "................"}},
        {"snowflake", {"................", ".......bb.......", "....b..bb..b....", ".....b.bb.b.....", "..b...bccb...b..", "...b...cc...b...",
                       "....bb.cc.bb....", ".bbbbbbccbbbbbb.", ".bbbbbbccbbbbbb.", "....bb.cc.bb....", "...b...cc...b...", "..b...bccb...b..",
                       ".....b.bb.b.....", "....b..bb..b....", ".......bb.......", "................"}},
        {"acorn", {"................", "................", ".......kk.......", ".......kNk......", "....kkkkkkkk....", "...kNnNnNnNnk...",
                   "..knNnNnNnNnNk..", "..kkkkkkkkkkkk..", "...kttttttttk...", "...ktwtttttnk...", "...kttttttnnk...", "....kttttnnk....",
                   ".....kttnnk.....", "......kttk......", ".......kk.......", "................"}},
        {"wind", {"................", "................", "...........kk...", "..........kggk..", ".kkkkkkkkk..kgk.", "kggggggggggggk..",
                  ".kkkkkkkkkkkk...", "................", "...kkkkkkkkkk...", "..kggggggggggk..", "...kkkkkkkkkgk..", "............kgk.",
                  "...........kgk..", "..........kk....", "................", "................"}},
        {"party", {"................", "........r..b....", "...y.........y..", ".......b..y.....", "..r......kk..r..", "........kyyk....",
                   ".b.....kyrrk....", "......kyyyyk..b.", ".....kbbyyyk....", "....kyyyrryk....", "...kyyrrrbyk....", "..kyyyyyyyk.....",
                   ".kYYYYYYYk......", "kkkkkkkkk.......", "................", "................"}},
        {"pickaxe", {"................", "...kkkkkkkk.....", ".kkggggggggkk...", "kgggkkkkkkgggk..", "kgk....knk..kgk.", "kk....knk....kk.",
                     ".....knk........", "....knk.........", "...knk..........", "..knk...........", ".knk............", "knk.............",
                     "kk..............", "................", "................", "................"}},
        {"wave", {"................", "................", "........kkkk....", "......kkbbbbk...", ".....kbbcwwbbk..", "....kbbcwkkwbk..",
                  "...kbbcwk..kwk..", "..kbbbck....k...", ".kbbbbck........", ".kbbbbbck....kk.", "kbbbbbbbckkkkbbk", "kbbbbbbbbbbbbbbk",
                  "kBBBBBBBBBBBBBBk", "kkkkkkkkkkkkkkkk", "................", "................"}},
        {"leaf", {"................", "...........kkk..", ".........kkooook", ".......kkoooooYk", "......kooooooYk.", ".....koooooYook.",
                  "....kooooYooook.", "...koooYooooook.", "...kooYoooooook.", "..koYoooooooook.", "..kYoooooooook..", "..kYoooooookk...",
                  ".kYkkkkkkkk.....", "kYk.............", "kk..............", "................"}},
        {"drop", {"................", ".......kk.......", "......kbbk......", "......kbbk......", ".....kbbbbk.....", ".....kbbbbk.....",
                  "....kbbbbbbk....", "...kbcbbbbbbk...", "...kbcbbbbbbk...", "..kbccbbbbbbBk..", "..kbcbbbbbbbBk..", "..kbbbbbbbbBBk..",
                  "...kbbbbbbBBk...", "....kBBBBBBk....", ".....kkkkkk.....", "................"}},
        {"rocks", {"................", "................", "................", "................", "......kkkk......", ".....kgggGk.....",
                   "....kgggGGGk....", "...kggGGGGGGkk..", "..kkkkkkkkkgggk.", ".kgggGkkgggGGGGk", "kgggGGGkgGGGGGGk", "kggGGGGGkGGGdddk",
                   "kGGGGddGkGGdddk.", "kkkkkkkkkkkkkkk.", "................", "................"}},
        {"hourglass", {"................", "..kkkkkkkkkkkk..", "..knnnnnnnnnnk..", "...kcsssssssk...", "...kcsssssssk...", "....kcssssk.....",
                       ".....kcssk......", "......kck.......", "......kck.......", ".....kcsck......", "....kccsssk.....", "...kccssssssk...",
                       "...kssssssssk...", "..knnnnnnnnnnk..", "..kkkkkkkkkkkk..", "................"}},
        {"shield", {"................", "..kkkkkkkkkkkk..", "..kbbbbbwbbbbk..", "..kbbbbbwbbbbk..", "..kbbbbbwbbbbk..", "..kwwwwwwwwwwk..",
                    "..kbbbbbwbbbbk..", "..kbbbbbwbbbbk..", "...kbbbbwbbbk...", "...kbbbbwbbbk...", "....kbbbwbbk....", ".....kbbwbk.....",
                    "......kbbk......", ".......kk.......", "................", "................"}},
        {"hatch", {"................", "......kkkk......", ".....kyyyyk.....", "....kyykyyyk....", "....kyyyyyyok...", "....kyyyyyyk....",
                   "...kwkyyyykwk...", "..kwwwkkkkwwwk..", "..kwwwwwwwwwwk..", "..kwwwwwwwwwgk..", "..kwwwwwwwwwgk..", "...kwwwwwwwgk...",
                   "....kwwwwwgk....", ".....kkkkkk.....", "................", "................"}},
        {"brood", {"................", "................", "................", ".....kkkkkk.....", "...kkwwswwskk...", "..kwwswwswwsk...",
                   ".kwwsk....kkk...", ".kwsk...........", ".kwsk.......kk..", ".kwwsk....kkNk..", "..kwwswwswwsk...", "...kkwwswwskk...",
                   ".....kkkkkk.....", "................", "................", "................"}},
        {"granary", {"................", ".......kk.......", "......kyyk......", "......kyYk......", "....kk.kk.kk....", "...kyyk..kyyk...",
                     "...kyYkkkkyYk...", "....kkkYYkkk....", "...kyyk..kyyk...", "...kyYkkkkyYk...", "....kkkYYkkk....", ".......kk.......",
                     ".......kk.......", "......kNNk......", ".......kk.......", "................"}},
        {"midden", {"................", "................", "................", "................", "................", "................",
                    ".......kkk......", ".....kkdGdkk....", "....kdGdddGdk...", "...kdddGddGddk..", "..kGddddGddddGk.", ".kdddGddddGdddk.",
                    "kkkkkkkkkkkkkkkk", "................", "................", "................"}},
        {"gallery", {"................", "................", "................", "..kkkkkkkkkkkk..", ".knnnnnnnnnnnnk.", ".knnnnddddnnnnk.",
                     ".knnnddddddnnnk.", ".knnddddddddnnk.", ".knnddddddddnnk.", ".knnddddddddnnk.", ".kntttttttttnnk.", ".knnnnnnnnnnnnk.",
                     "..kkkkkkkkkkkk..", "................", "................", "................"}},
    };
    return D;
}

const Def* findDef(const std::string& id) {
    for (const Def& d : defs()) if (id == d.id) return &d;
    return nullptr;
}

} // namespace

const std::vector<std::string>& iconIds() {
    static const std::vector<std::string> ids = [] {
        std::vector<std::string> v;
        for (const Def& d : defs()) v.push_back(d.id);
        return v;
    }();
    return ids;
}

bool iconExists(const std::string& id) { return findDef(id) != nullptr; }

IconImage iconImage(const std::string& id) {
    const Def* d = findDef(id);
    if (!d) d = findDef("dot");
    IconImage img;
    img.id = d->id;
    img.px.assign(size_t(ICON_SIZE * ICON_SIZE), 0);
    const auto& pal = palette();
    for (int y = 0; y < ICON_SIZE; y++) {
        const std::string row = d->rows[size_t(y)];
        for (int x = 0; x < ICON_SIZE && x < int(row.size()); x++) {
            const auto it = pal.find(row[size_t(x)]);
            if (it != pal.end()) img.px[size_t(y * ICON_SIZE + x)] = hexU32(it->second);
        }
    }
    return img;
}

std::vector<std::string> iconProblems() {
    std::vector<std::string> out;
    const auto& pal = palette();
    for (const Def& d : defs()) {
        for (int y = 0; y < ICON_SIZE; y++) {
            const std::string row = d.rows[size_t(y)] ? d.rows[size_t(y)] : "";
            if (int(row.size()) != ICON_SIZE) out.push_back(std::string(d.id) + " row " + std::to_string(y) + " has " + std::to_string(row.size()) + " chars");
            for (char ch : row)
                if (ch != '.' && !pal.count(ch)) out.push_back(std::string(d.id) + " row " + std::to_string(y) + " uses unknown colour '" + ch + "'");
        }
    }
    return out;
}

} // namespace ant
