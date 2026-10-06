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
//   --bench-render N                with --shot: render N frames (sim at 1x, UI as requested) and log frame times;
//                                   the picture is the last frame
//      --sample                      ...and log where the frame time goes (functions / source lines)
//   --load FILE                     open a .antsave (native or web) instead of a new world
//   --data DIR                      keep settings, saves and logs in DIR instead of %APPDATA%\AntColony
//   UI in screenshots (with --shot):
//      --hud                         draw the HUD (cards, toolbar, notices, legend)
//      --tab colony|story|manage|upgrades|world|game   open the side panel on that tab
//      --menu                        show the main menu (over the world)
//      --select                      select an ant (the inspector card)
//      --tool inspect|plan|chamber|unplan   active tool (tool options bar)
//      --scale S                     UI scale (default 1; the game uses the monitor DPI)
//   --lightning                     with --shot: lightning strikes at the camera just before the picture
//   --no-shaders                    draw without the lighting shader (the fallback used when shaders fail)
//   --no-bloom                      draw without the glow (bloom) only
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
    int benchRender = 0;   // with --shot: time this many frames (the log gets ms per frame) instead of saving a picture
    bool sample = false;   // with --bench-render: also log a sampling profile of the frames
    int shotW = 1920, shotH = 1080;
    std::optional<std::array<double, 3>> cam;
    std::string seed, biome;
    std::optional<int64_t> tick;
    bool showPlan = false, showMoisture = false, showTrails = false;
    std::optional<std::string> weather, until;
    int runTicks = 0, afterTicks = 0;
    std::optional<std::array<uint32_t, 4>> randState;
    int roles = 0;   // 0 pips, 1 tint, 2 off
    std::optional<std::string> load, tab, tool;
    bool hud = false, menu = false, select = false;
    bool lightning = false, noShaders = false, noBloom = false;
    double scale = 1;
    std::vector<std::string> errors;

    static CommandLine parse(const std::vector<std::string>& args);
};

} // namespace ant
