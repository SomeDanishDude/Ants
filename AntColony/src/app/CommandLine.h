#pragma once
// AntColony.exe command line:
//   --smoke out.png                 toolchain check (window, fonts, shader, PNG)
//   --shot out.png                  render one frame off-screen and save it, then exit
//      --size 1920x1080              shot size (default 1920x1080)
//      --cam x,y,zoom                camera centre in cells + zoom (default: the start view)
//   --seed S  --biome B             world to open (default: random)
//   --tick T                        clock tick (default: the world's start time)
//   --show plan,moisture,trails     start with these overlays on (same as the P / M / T keys)
//   --weather KEY                   force a weather state for the first day (clear, rain, storm, deluge, ...)
//   --run N                         with --shot: simulate N ticks before taking the picture
//   --until KIND                    with --shot --run: stop early once a spider/centipede/mole/bird/worm/raider
//                                   turns up on its own (nothing is spawned) and frame it
//   --after N                       with --until: keep simulating N more ticks, still framing that visitor
//   --rand a,b,c,d                  fixed runtime randomness (tests / comparing with the web version)
//   --roles pips|tint|off            how ant roles are shown (same as the R key)
//   --icon-sheet out.png            save every pixel icon as a labelled sheet (for review), then exit
//   --dev                           dev keys in Release builds (always on in Debug builds)
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace ant {

struct CommandLine {
    bool dev = false;
    std::optional<std::string> smoke, shot, iconSheet;
    int shotW = 1920, shotH = 1080;
    std::optional<std::array<double, 3>> cam;
    std::string seed, biome;
    std::optional<int64_t> tick;
    bool showPlan = false, showMoisture = false, showTrails = false;
    std::optional<std::string> weather, until;
    int runTicks = 0, afterTicks = 0;
    std::optional<std::array<uint32_t, 4>> randState;
    int roles = 0;   // 0 pips, 1 tint, 2 off
    std::vector<std::string> errors;

    static CommandLine parse(const std::vector<std::string>& args);
};

} // namespace ant
