#pragma once
// A random (but climate-driven) weather machine: states, smoothed cloud/rain/wind/fog, temperature,
// precipitation into real water/snow cells, drifting clouds and lightning (exact port of weather.js).
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace ant {

class Rng;
class Sim;
struct Climate;

enum class WeatherState : uint8_t { Clear, Partly, Overcast, Drizzle, Rain, Storm, Deluge, Fog, Heat, Windy, Count };

struct WeatherDef {
    const char* key;
    double cloud, rain, wind, temp, mean;
    const char* label;
    double lightning, fog;
};
const WeatherDef& weatherDef(WeatherState s);
std::optional<WeatherState> weatherFromKey(const std::string& key);
inline bool weatherSevere(WeatherState s) { return s == WeatherState::Storm || s == WeatherState::Deluge; }

struct Cloud { double x = 0, y = 0; int sprite = 0; double scale = 1, speed = 1; };

struct Lightning { int x = 0, y = 0; int t = 0; std::vector<std::array<double, 2>> path; };

class Weather {
public:
    explicit Weather(Sim& sim);

    const WeatherDef& def() const { return weatherDef(state); }
    std::string label() const;
    double seasonalTemp(double dayF) const;
    double annualMean() const;
    double tempAt(double depth) const;           // temperature at a depth (cells below the ground line)
    WeatherState pickNext(Rng& rng) const;
    void force(WeatherState s, std::optional<double> days = std::nullopt);
    void update();
    void strike(int x);
    double evapSoil() const;                     // evaporation helpers used by physics
    double evapWater() const { return evapSoil() * 0.004; }

    Sim& sim;
    const Climate& climate;
    WeatherState state = WeatherState::Clear;
    double timeLeft = 0.6;                       // days
    WeatherState next = WeatherState::Partly;
    bool warned = false;
    // smoothed values
    double cloud = 0.1, rain = 0, wind = 0.2, fog = 0;
    int windDir = 1;
    double tempOffset = 0, tempNoise = 0, temp = 15;
    bool precipSnow = false;
    double droughtDays = 0;
    std::optional<Lightning> lightning;
    std::vector<Cloud> clouds;
    double rainCarry = 0;
    int stormCount = 0;
    double warnLead = 0.12;

private:
    void precipitate();
    void updateClouds();
    void updateLightning();
};

} // namespace ant
