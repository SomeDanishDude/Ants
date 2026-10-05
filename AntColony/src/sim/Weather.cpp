#include "sim/Weather.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "core/JsMath.h"
#include "core/Rng.h"
#include "sim/Colony.h"
#include "sim/Creatures.h"
#include "sim/Data.h"
#include "sim/Events.h"
#include "sim/Nest.h"
#include "sim/Sim.h"
#include "sim/Story.h"
#include "sim/World.h"

namespace ant {

namespace {

using WS = WeatherState;

const WeatherDef DEFS[] = {
    {"clear", 0.06, 0, 0.15, 1.5, 0.9, "Clear", 0, 0},
    {"partly", 0.35, 0, 0.25, 0, 0.6, "Partly cloudy", 0, 0},
    {"overcast", 0.8, 0, 0.3, -1, 0.45, "Overcast", 0, 0},
    {"drizzle", 0.85, 0.12, 0.25, -2, 0.35, "Drizzle", 0, 0},
    {"rain", 0.93, 0.4, 0.4, -3, 0.32, "Rain", 0, 0},
    {"storm", 1, 0.72, 0.85, -4, 0.17, "Thunderstorm", 1, 0},
    {"deluge", 1, 1.0, 0.6, -4, 0.13, "Deluge", 0.6, 0},
    {"fog", 0.5, 0, 0.04, -1, 0.22, "Fog", 0, 1},
    {"heat", 0.02, 0, 0.1, 7, 1.2, "Heatwave", 0, 0},
    {"windy", 0.4, 0, 1.0, -1, 0.3, "Windy", 0, 0},
};

// which states naturally follow which (others are possible but rarer)
const std::vector<WS>& nextOf(WS s) {
    static const std::vector<WS> N[] = {
        {WS::Clear, WS::Partly, WS::Heat, WS::Windy, WS::Fog},          // clear
        {WS::Clear, WS::Overcast, WS::Windy, WS::Partly},               // partly
        {WS::Drizzle, WS::Rain, WS::Storm, WS::Partly, WS::Fog},        // overcast
        {WS::Rain, WS::Overcast, WS::Partly},                           // drizzle
        {WS::Drizzle, WS::Storm, WS::Overcast, WS::Deluge},             // rain
        {WS::Rain, WS::Deluge, WS::Overcast},                           // storm
        {WS::Storm, WS::Rain},                                          // deluge
        {WS::Clear, WS::Partly, WS::Overcast},                          // fog
        {WS::Clear, WS::Heat, WS::Partly, WS::Storm},                   // heat
        {WS::Partly, WS::Clear, WS::Overcast, WS::Storm},               // windy
    };
    return N[size_t(s)];
}

} // namespace

const WeatherDef& weatherDef(WeatherState s) { return DEFS[size_t(s)]; }

std::optional<WeatherState> weatherFromKey(const std::string& key) {
    for (size_t i = 0; i < size_t(WS::Count); i++) if (key == DEFS[i].key) return WeatherState(i);
    return std::nullopt;
}

Weather::Weather(Sim& s) : sim(s), climate(s.biome->climate) {}

std::string Weather::label() const {
    if (def().rain > 0 && precipSnow) return state == WS::Storm || state == WS::Deluge ? "Blizzard" : "Snow";
    return def().label;
}

// temps[] are season mid-points; interpolate smoothly around the year
double Weather::seasonalTemp(double dayF) const {
    const auto& t = climate.temps;
    const double pos = (dayF / SEASON_DAYS) - 0.5;
    const int i = int(std::floor(pos));
    const double f = pos - i;
    const double a = t[size_t(((i % 4) + 4) % 4)], b = t[size_t((((i + 1) % 4) + 4) % 4)];
    return js::lerp(a, b, js::smooth(f));
}

double Weather::annualMean() const {
    const auto& t = climate.temps;
    return (t[0] + t[1] + t[2] + t[3]) / 4;
}

double Weather::tempAt(double depth) const {
    if (depth <= 0) return temp;
    const double daily = seasonalTemp(sim.time.dayFloat()) + tempOffset * 0.5;
    const double mean = annualMean();
    const double slow = mean + (daily - mean) * std::exp(-depth / 140);
    return slow + (temp - daily) * std::exp(-depth / 14);
}

WeatherState Weather::pickNext(Rng& rng) const {
    const int season = sim.time.season();
    const double r = climate.rain[size_t(season)], s = climate.storm[size_t(season)], hum = climate.humidity;
    std::vector<std::pair<WS, double>> w = {
        {WS::Clear, (1 - r) * 1.2}, {WS::Partly, 0.6}, {WS::Overcast, 0.3 + r * 0.6}, {WS::Drizzle, r * 0.6},
        {WS::Rain, r}, {WS::Storm, r * s * 2.4}, {WS::Deluge, r * s * 0.7}, {WS::Fog, (season >= 2 ? 0.25 : 0.08) * hum},
        {WS::Heat, season == 1 ? (1 - hum) * 0.35 : 0.02}, {WS::Windy, 0.15},
    };
    if (sim.events && sim.events->droughtDays > 0) {
        for (auto& [k, v] : w) {
            if (k == WS::Drizzle || k == WS::Rain || k == WS::Deluge) v *= 0.1;
            else if (k == WS::Storm) v *= 0.3;
            else if (k == WS::Heat) v *= 3;
        }
    }
    const auto& near = nextOf(state);
    for (auto& [k, v] : w) v *= std::find(near.begin(), near.end(), k) != near.end() ? 1 : 0.18;
    return rng.weighted(w);
}

void Weather::force(WeatherState s, std::optional<double> days) {
    state = s;
    timeLeft = days ? *days : weatherDef(s).mean;
    next = pickNext(sim.rand);
    warned = !weatherSevere(next);
    if (weatherSevere(s)) stormCount++;
    SimEvent ev;
    ev.kind = SimEvent::Kind::WeatherChanged;
    ev.a = weatherDef(s).key;
    ev.forced = true;
    sim.outbox.push_back(std::move(ev));
}

void Weather::update() {
    Rng& rng = sim.rand;
    const Time& time = sim.time;
    const double dtDay = 1.0 / DAY_TICKS;
    timeLeft -= dtDay;
    if (timeLeft <= 0) {
        const WS prev = state;
        state = next;
        timeLeft = std::max(0.06, rng.expo(weatherDef(state).mean));
        next = pickNext(rng);
        warned = false;
        if (weatherSevere(state)) stormCount++;
        if (prev != state) {
            SimEvent ev;
            ev.kind = SimEvent::Kind::WeatherChanged;
            ev.a = weatherDef(state).key;
            ev.b = weatherDef(prev).key;
            sim.outbox.push_back(std::move(ev));
        }
    }
    // early warning for severe weather
    const double lead = warnLead * (sim.colonyHas("weatherSense") ? 2.5 : 1);
    if (!warned && weatherSevere(next) && timeLeft < lead) {
        warned = true;
        SimEvent ev;
        ev.kind = SimEvent::Kind::StormWarning;
        ev.a = weatherDef(next).key;
        sim.outbox.push_back(std::move(ev));
    }

    // smooth the visible parameters toward the state's targets
    const WeatherDef& d = weatherDef(state);
    const double k = 0.0025;
    cloud += (d.cloud - cloud) * k;
    rain += (d.rain - rain) * k * 1.4;
    wind += (d.wind - wind) * k;
    fog += (d.fog - fog) * k;
    tempOffset += (d.temp - tempOffset) * 0.0008;
    if ((time.tick & 63) == 0) {
        tempNoise = js::clamp(tempNoise + rng.range(-0.35, 0.35), -3.5, 3.5);
        if (rng.chance(0.01)) windDir = -windDir;
    }
    const double diurnal = climate.diurnal * std::sin(((time.hour() - 9) / 24) * std::numbers::pi * 2);
    const double evOff = sim.events ? sim.events->tempShift : 0;
    temp = seasonalTemp(time.dayFloat()) + diurnal * (1 - cloud * 0.5) + tempOffset + tempNoise + evOff;
    precipSnow = temp < 0.8 && climate.snow;

    // drought tracking
    if (rain > 0.1) droughtDays = std::max(0.0, droughtDays - dtDay * 6);
    else droughtDays += dtDay * (temp > 20 ? 1.2 : 0.6);

    updateClouds();
    precipitate();
    updateLightning();
}

// Spawn real water / snow cells on the ground.
void Weather::precipitate() {
    if (rain < 0.02) return;
    World& world = *sim.world;
    const int W = world.W;
    Rng& rng = sim.rand;
    const double rate = rain * rain * (W / 100.0) * 2.2 * (precipSnow ? 0.5 : 1);
    rainCarry += rate;
    int n = int(std::floor(rainCarry));
    rainCarry -= n;
    while (n-- > 0) {
        const int x = rng.integer(W);
        const int y = world.colTop(x) - 1;
        if (y < 1) continue;
        const int i = y * W + x;
        if (world.mat[i] != M::AIR) continue;
        if (precipSnow) world.set(i, M::SNOW, 0);
        else world.set(i, M::WATER, uint8_t(rng.integer(2)));
    }
}

void Weather::updateClouds() {
    const int W = sim.world->W;
    const double surfBase = sim.world->surfBase;
    Rng& rng = sim.rand;
    const int target = int(js::round(3 + cloud * 20));
    if (int(clouds.size()) < target && rng.chance(0.02)) {
        const bool big = cloud > 0.7;
        Cloud c;
        c.x = windDir > 0 ? -80 : W + 80;
        c.y = rng.range(8, surfBase * 0.42);
        c.sprite = rng.integer(16);
        c.scale = big ? rng.range(1.3, 2.2) : rng.range(0.7, 1.4);
        c.speed = rng.range(0.6, 1.4);
        clouds.push_back(c);
    }
    if (clouds.empty() && target > 0) {
        for (int n = 0; n < target; n++) {
            Cloud c;
            c.x = rng.range(-50, W + 50);
            c.y = rng.range(8, surfBase * 0.42);
            c.sprite = rng.integer(16);
            c.scale = rng.range(0.8, 1.6);
            c.speed = rng.range(0.6, 1.4);
            clouds.push_back(c);
        }
    }
    const double v = (0.01 + wind * 0.06) * windDir;
    for (Cloud& c : clouds) c.x += v * c.speed;
    if (int(clouds.size()) > target + 2 && rng.chance(0.01)) {
        // let one drift away: remove one that is off-screen
        const auto it = std::find_if(clouds.begin(), clouds.end(), [W](const Cloud& c) { return c.x < -100 || c.x > W + 100; });
        if (it != clouds.end()) clouds.erase(it);
    }
    std::erase_if(clouds, [W](const Cloud& c) { return !(c.x > -200 && c.x < W + 200); });
}

void Weather::updateLightning() {
    if (lightning) {
        lightning->t -= 1;
        if (lightning->t <= 0) lightning.reset();
    }
    const double L = def().lightning;
    if (!L || precipSnow || lightning) return;
    if (sim.rand.chance(0.0016 * L * rain)) strike(sim.rand.integer(sim.world->W));
}

void Weather::strike(int x) {
    World& world = *sim.world;
    Rng& rng = sim.rand;
    const int gy = world.colTop(x);
    Lightning L;
    const double px = x + rng.range(-40, 40), py = 0;
    const int steps = 14;
    for (int s = 0; s <= steps; s++) {
        const double t = double(s) / steps;
        const double jitter = s < steps ? rng.range(-6, 6) : 0;
        L.path.push_back({js::lerp(px, x, t) + jitter, js::lerp(py, gy, t)});
    }
    L.x = x; L.y = gy; L.t = 14;
    lightning = std::move(L);
    SimEvent ev;
    ev.kind = SimEvent::Kind::Lightning;
    ev.x = x; ev.y = gy;
    sim.outbox.push_back(std::move(ev));
    // fulgurite: fused sand at the strike point
    for (int k = 0; k < 6; k++) {
        const int yy = gy + k, i = yy * world.W + x;
        if (world.inb(x, yy) && world.mat[i] == M::SAND) world.set(i, M::ROCK, 0);
    }
    if (sim.nest && std::any_of(sim.nest->entrances.begin(), sim.nest->entrances.end(), [x](const Entrance& e) { return std::abs(e.x - x) < 60; })) {
        StoryOpts o;
        o.kind = StoryKind::Bad; o.icon = "lightning"; o.x = x; o.y = gy;
        storyEvent(sim, "Lightning struck near the nest!", o);
    }
    if (sim.colony) sim.colony->lightningAt(x, gy);
    if (sim.creatures) sim.creatures->lightningAt(x, gy);
}

double Weather::evapSoil() const {
    const double sun = sim.time.daylight() * (1 - cloud * 0.8);
    return js::clamp((temp - 2) / 28, 0, 1.3) * (0.08 + sun * 0.5) * (1 - climate.humidity * 0.4) * (rain > 0.05 ? 0 : 1);
}

} // namespace ant
