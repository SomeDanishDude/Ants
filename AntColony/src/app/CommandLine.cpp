#include "app/CommandLine.h"

#include <algorithm>
#include <cstdio>
#include <sstream>

namespace ant {

CommandLine CommandLine::parse(const std::vector<std::string>& args) {
    CommandLine cl;
#ifdef _DEBUG
    cl.dev = true;
#endif
    auto value = [&](size_t& i) -> std::optional<std::string> {
        if (i + 1 < args.size()) return args[++i];
        cl.errors.push_back("missing value after " + args[i]);
        return std::nullopt;
    };
    for (size_t i = 0; i < args.size(); i++) {
        const std::string& a = args[i];
        if (a == "--dev") cl.dev = true;
        else if (a == "--smoke") { if (auto v = value(i)) cl.smoke = *v; }
        else if (a == "--shot") { if (auto v = value(i)) cl.shot = *v; }
        else if (a == "--icon-sheet") { if (auto v = value(i)) cl.iconSheet = *v; }
        else if (a == "--data") { (void)value(i); }   // handled in main() before logging starts
        else if (a == "--sample") cl.sample = true;
        else if (a == "--bench-render") { if (auto v = value(i)) cl.benchRender = std::max(1, std::stoi(*v)); }
        else if (a == "--load") { if (auto v = value(i)) cl.load = *v; }
        else if (a == "--tab") { if (auto v = value(i)) cl.tab = *v; }
        else if (a == "--tool") { if (auto v = value(i)) cl.tool = *v; }
        else if (a == "--hud") cl.hud = true;
        else if (a == "--lightning") cl.lightning = true;
        else if (a == "--no-shaders") cl.noShaders = true;
        else if (a == "--no-bloom") cl.noBloom = true;
        else if (a == "--menu") cl.menu = true;
        else if (a == "--select") cl.select = true;
        else if (a == "--scale") { if (auto v = value(i)) cl.scale = std::clamp(std::stod(*v), 0.5, 4.0); }
        else if (a == "--seed") { if (auto v = value(i)) cl.seed = *v; }
        else if (a == "--biome") { if (auto v = value(i)) cl.biome = *v; }
        else if (a == "--tick") { if (auto v = value(i)) cl.tick = std::stoll(*v); }
        else if (a == "--weather") { if (auto v = value(i)) cl.weather = *v; }
        else if (a == "--until") { if (auto v = value(i)) cl.until = *v; }
        else if (a == "--after") { if (auto v = value(i)) cl.afterTicks = std::max(0, std::stoi(*v)); }
        else if (a == "--run") { if (auto v = value(i)) cl.runTicks = std::max(0, std::stoi(*v)); }
        else if (a == "--roles") {
            if (auto v = value(i)) {
                if (*v == "pips") cl.roles = 0;
                else if (*v == "tint") cl.roles = 1;
                else if (*v == "off") cl.roles = 2;
                else cl.errors.push_back("bad --roles " + *v);
            }
        }
        else if (a == "--rand") {
            if (auto v = value(i)) {
                unsigned r[4] = {};
                if (std::sscanf(v->c_str(), "%u,%u,%u,%u", &r[0], &r[1], &r[2], &r[3]) == 4) cl.randState = std::array<uint32_t, 4>{r[0], r[1], r[2], r[3]};
                else cl.errors.push_back("bad --rand " + *v);
            }
        }
        else if (a == "--show") {
            if (auto v = value(i)) {
                std::stringstream ss(*v);
                std::string item;
                while (std::getline(ss, item, ',')) {
                    if (item == "plan") cl.showPlan = true;
                    else if (item == "moisture") cl.showMoisture = true;
                    else if (item == "trails") cl.showTrails = true;
                    else cl.errors.push_back("unknown overlay " + item);
                }
            }
        }
        else if (a == "--size") {
            if (auto v = value(i)) {
                int w = 0, h = 0;
                if (std::sscanf(v->c_str(), "%dx%d", &w, &h) == 2 && w > 0 && h > 0) { cl.shotW = w; cl.shotH = h; }
                else cl.errors.push_back("bad --size " + *v);
            }
        } else if (a == "--cam") {
            if (auto v = value(i)) {
                double x = 0, y = 0, z = 0;
                if (std::sscanf(v->c_str(), "%lf,%lf,%lf", &x, &y, &z) == 3) cl.cam = std::array<double, 3>{x, y, z};
                else cl.errors.push_back("bad --cam " + *v);
            }
        } else {
            cl.errors.push_back("unknown argument " + a);
        }
    }
    return cl;
}

} // namespace ant
