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
//   --dev                           dev keys in Release builds (always on in Debug builds)
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace ant {

struct CommandLine {
    bool dev = false;
    std::optional<std::string> smoke, shot;
    int shotW = 1920, shotH = 1080;
    std::optional<std::array<double, 3>> cam;
    std::string seed, biome;
    std::optional<int64_t> tick;
    bool showPlan = false, showMoisture = false, showTrails = false;
    std::optional<std::string> weather;
    int runTicks = 0;
    std::vector<std::string> errors;

    static CommandLine parse(const std::vector<std::string>& args);
};

} // namespace ant
