#pragma once
// Random event director (port of events.js): every in-game hour each possible event rolls the
// (true random) dice, scaled per season, colony size, daylight and climate. Plus the everyday
// small prey that turns up in the vegetation. The player can switch random events off
// (`enabled`); there is no way to trigger them by hand (the god tools were removed).
#include <array>
#include <cstdint>
#include <optional>
#include <string>

namespace ant {

class Sim;

class Events {
public:
    explicit Events(Sim& sim);
    void update();

    Sim& sim;
    double mastDays = 0, droughtDays = 0, tempShift = 0;
    double shiftTarget = 0, shiftDays = 0;
    int64_t lastHour = -1;
    double recentRain = 0;
    bool enabled = true;
    double wormCooldown = 0;
    double preyAcc = 0;

    // the individual events (public for tests)
    void deadInsect(std::optional<int> x = std::nullopt);
    void fruitfall();
    void spider(std::optional<double> x = std::nullopt);
    void bird();
    void centipede(std::optional<double> x = std::nullopt);
    void raid();
    void mole(std::optional<double> y = std::nullopt);
    void worms();
    void heatwave();
    void drought();
    void coldSnap();
    void cloudburst();
    void mast();
    void windstorm();

private:
    void roll();
    void smallPrey(double dt);
    void foodCluster(int x, int n, uint8_t type, double spread);
    double nestX() const;
};

} // namespace ant
