#include "app/Settings.h"

#include <fstream>
#include <sstream>

#include <nlohmann/json.hpp>

#include "platform/Log.h"
#include "platform/Paths.h"

namespace ant {

namespace {
std::filesystem::path file() { return paths::appData() / "settings.json"; }
}

Settings Settings::load() {
    Settings s;
    std::ifstream f(file());
    if (!f) return s;
    std::stringstream ss;
    ss << f.rdbuf();
    const auto j = nlohmann::json::parse(ss.str(), nullptr, false);
    if (!j.is_object()) { log::info("settings.json is damaged; using defaults"); return s; }
    if (const auto w = j.find("window"); w != j.end() && w->is_object()) {
        s.window.valid = true;
        s.window.x = w->value("x", s.window.x);
        s.window.y = w->value("y", s.window.y);
        s.window.w = w->value("w", s.window.w);
        s.window.h = w->value("h", s.window.h);
        s.window.maximized = w->value("maximized", s.window.maximized);
        s.window.fullscreen = w->value("fullscreen", s.window.fullscreen);
    }
    s.slowOnEvents = j.value("slowOnEvents", s.slowOnEvents);
    s.showFps = j.value("showFps", s.showFps);
    return s;
}

void Settings::save() const {
    nlohmann::ordered_json j;
    if (window.valid)
        j["window"] = {{"x", window.x}, {"y", window.y}, {"w", window.w}, {"h", window.h}, {"maximized", window.maximized}, {"fullscreen", window.fullscreen}};
    j["slowOnEvents"] = slowOnEvents;
    j["showFps"] = showFps;
    std::ofstream f(file(), std::ios::trunc);
    if (f) f << j.dump(2) << "\n";
    else log::info("cannot write settings.json");
}

} // namespace ant
