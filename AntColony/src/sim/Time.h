#pragma once
// In-game clock: ticks -> day / hour / season / daylight (exact port of weather.js Time + core.js constants).
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

#include "core/JsMath.h"

namespace ant {

constexpr int DAY_TICKS = 60 * 150;              // one in-game day = 2.5 real minutes at 1x
constexpr double HOUR_TICKS = DAY_TICKS / 24.0;
constexpr int SEASON_DAYS = 10;
constexpr int YEAR_DAYS = SEASON_DAYS * 4;

struct Time {
    int64_t tick = 0;

    int day() const { return int(tick / DAY_TICKS); }
    double dayFloat() const { return double(tick) / DAY_TICKS; }
    double hour() const { return double(tick % DAY_TICKS) / HOUR_TICKS; }
    int season() const { return (day() / SEASON_DAYS) % 4; }
    int dayOfSeason() const { return day() % SEASON_DAYS; }
    int year() const { return day() / YEAR_DAYS; }
    // 0 = night, 1 = full daylight
    double daylight() const {
        const double h = hour();
        if (h < 5 || h > 20.5) return 0;
        if (h < 7.5) return js::smooth((h - 5) / 2.5);
        if (h > 18) return js::smooth((20.5 - h) / 2.5);
        return 1;
    }
    std::string clock() const {
        const double h = hour();
        const int hh = int(std::floor(h)), mm = int(std::floor((h - hh) * 60));
        char b[8];
        std::snprintf(b, sizeof b, "%02d:%02d", hh, mm - (mm % 10));
        return b;
    }
};

} // namespace ant
