#pragma once
// Static game data: biomes (terrain + climate + vegetation) and ant species.
// Exact port of data.js. Lists keep the JS object key order, which matters for weighted picks.
#include <array>
#include <string>
#include <utility>
#include <vector>

#include "sim/Materials.h"

namespace ant {

class Rng;

struct Climate {
    std::array<double, 4> temps{};
    double diurnal = 0, humidity = 0;
    std::array<double, 4> rain{}, storm{};
    bool snow = false;
};

struct BiomePlants { double grass = 0, flower = 0, tallgrass = 0, bush = 0, fern = 0, succulent = 0, cactus = 0; };

struct BiomeBackdrop { std::string farColor, nearColor, trunk, style; };   // (far/near are macros in windows.h)

struct Biome {
    std::string key, name;
    double surfAmp = 0, hillFreq = 0;
    std::array<double, 2> topsoil{};
    std::vector<std::pair<uint8_t, double>> layers;   // material -> weight, insertion order
    double lenses = 0, rocks = 0;
    std::array<double, 2> waterTable{};
    Climate climate;
    BiomePlants plants;
    std::array<int, 2> trees{};
    std::vector<std::string> treeKinds, flowers;
    BiomeBackdrop backdrop;
};

struct SpeciesColors { std::string head, thorax, gaster, legs; };

struct Species {
    std::string key, name, latin;
    SpeciesColors colors;
    double size = 1, speed = 1, eggRate = 1, dig = 1, strength = 1;
    std::array<double, 2> lifespan{};
    double seedBonus = 1;
    bool rafting = false;
    double droughtTol = 0.5, coldTol = 0.5, aggression = 0.5;
    std::vector<std::pair<std::string, double>> biomes;   // insertion order
    std::string blurb;
};

const std::vector<Biome>& biomes();        // meadow, forest, scrub, mediterranean, prairie, tropical
const std::vector<Species>& speciesList(); // lasius, messor, formica, camponotus, solenopsis, pogonomyrmex
int biomeIndex(const std::string& key);    // -1 if unknown
int speciesIndex(const std::string& key);  // -1 if unknown
int pickSpecies(Rng& rng, const std::string& biomeKey);

} // namespace ant
