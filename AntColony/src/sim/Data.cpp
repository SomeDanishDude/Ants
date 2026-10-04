#include "sim/Data.h"

#include "core/Rng.h"

namespace ant {

static std::vector<Biome> makeBiomes() {
    std::vector<Biome> v;
    {
        Biome b;
        b.key = "meadow"; b.name = "Temperate Meadow";
        b.surfAmp = 12; b.hillFreq = 0.0045; b.topsoil = {8, 16};
        b.layers = {{M::LOAM, 3}, {M::SAND, 4}, {M::CLAY, 2}, {M::GRAVEL, 1}};
        b.lenses = 7; b.rocks = 1.0; b.waterTable = {250, 400};
        b.climate = {{13, 23, 11, -3}, 7, 0.55, {0.34, 0.24, 0.32, 0.3}, {0.12, 0.22, 0.12, 0.04}, true};
        b.plants = {26, 7, 2, 1.2, 0, 0, 0};
        b.trees = {2, 4}; b.treeKinds = {"apple", "apple", "oak"};
        b.flowers = {"daisy", "daisy", "buttercup", "goldenrod", "poppy", "clover"};
        b.backdrop = {"#8eaa86", "#6c9a5f", "#5b4a3c", "round"};
        v.push_back(b);
    }
    {
        Biome b;
        b.key = "forest"; b.name = "Forest Edge";
        b.surfAmp = 16; b.hillFreq = 0.005; b.topsoil = {14, 24};
        b.layers = {{M::LOAM, 5}, {M::SAND, 2}, {M::CLAY, 3}, {M::GRAVEL, 1}};
        b.lenses = 8; b.rocks = 1.2; b.waterTable = {220, 360};
        b.climate = {{11, 20, 10, -4}, 5, 0.72, {0.4, 0.3, 0.42, 0.34}, {0.1, 0.18, 0.12, 0.05}, true};
        b.plants = {14, 3, 0.5, 2.2, 4, 0, 0};
        b.trees = {4, 7}; b.treeKinds = {"oak", "birch", "pine", "pine", "apple"};
        b.flowers = {"bluebell", "daisy", "foxglove", "clover"};
        b.backdrop = {"#6f8f6c", "#4f7a4a", "#4a3a2e", "mixed"};
        v.push_back(b);
    }
    {
        Biome b;
        b.key = "scrub"; b.name = "Dry Scrubland";
        b.surfAmp = 20; b.hillFreq = 0.006; b.topsoil = {3, 7};
        b.layers = {{M::SAND, 7}, {M::GRAVEL, 3}, {M::CLAY, 2}, {M::LOAM, 1}};
        b.lenses = 6; b.rocks = 1.7; b.waterTable = {380, 480};
        b.climate = {{21, 33, 22, 10}, 12, 0.2, {0.12, 0.05, 0.12, 0.18}, {0.3, 0.4, 0.3, 0.2}, false};
        b.plants = {7, 1.5, 1, 1.0, 0, 2.2, 0.9};
        b.trees = {0, 2}; b.treeKinds = {"acacia"};
        b.flowers = {"poppy", "goldenrod", "desertmarigold"};
        b.backdrop = {"#c9a77e", "#a7a06a", "#6b543f", "mesa"};
        v.push_back(b);
    }
    {
        Biome b;
        b.key = "mediterranean"; b.name = "Mediterranean Hills";
        b.surfAmp = 18; b.hillFreq = 0.005; b.topsoil = {6, 12};
        b.layers = {{M::CLAY, 3}, {M::SAND, 4}, {M::LOAM, 3}, {M::GRAVEL, 2}};
        b.lenses = 7; b.rocks = 1.4; b.waterTable = {300, 450};
        b.climate = {{17, 28, 19, 9}, 9, 0.38, {0.28, 0.06, 0.3, 0.44}, {0.15, 0.2, 0.22, 0.12}, false};
        b.plants = {12, 6, 2, 1.6, 0, 0.8, 0};
        b.trees = {1, 3}; b.treeKinds = {"olive", "olive", "pine"};
        b.flowers = {"poppy", "lavender", "daisy", "goldenrod"};
        b.backdrop = {"#a3ad87", "#7d8f5c", "#5e4d3c", "round"};
        v.push_back(b);
    }
    {
        Biome b;
        b.key = "prairie"; b.name = "Tallgrass Prairie";
        b.surfAmp = 8; b.hillFreq = 0.003; b.topsoil = {16, 28};
        b.layers = {{M::LOAM, 5}, {M::CLAY, 3}, {M::SAND, 2}, {M::GRAVEL, 1}};
        b.lenses = 6; b.rocks = 0.6; b.waterTable = {260, 420};
        b.climate = {{12, 27, 11, -8}, 10, 0.45, {0.3, 0.26, 0.22, 0.24}, {0.2, 0.32, 0.15, 0.06}, true};
        b.plants = {22, 5, 9, 0.4, 0, 0, 0};
        b.trees = {0, 2}; b.treeKinds = {"oak"};
        b.flowers = {"goldenrod", "coneflower", "daisy", "lavender"};
        b.backdrop = {"#a9b48a", "#8fa166", "#5b4a3c", "flat"};
        v.push_back(b);
    }
    {
        Biome b;
        b.key = "tropical"; b.name = "Tropical Clearing";
        b.surfAmp = 14; b.hillFreq = 0.005; b.topsoil = {10, 20};
        b.layers = {{M::CLAY, 5}, {M::LOAM, 3}, {M::SAND, 2}, {M::GRAVEL, 1}};
        b.lenses = 7; b.rocks = 0.8; b.waterTable = {200, 330};
        b.climate = {{27, 29, 27, 25}, 6, 0.85, {0.45, 0.55, 0.45, 0.3}, {0.25, 0.35, 0.25, 0.15}, false};
        b.plants = {16, 5, 3, 2.5, 3, 0, 0};
        b.trees = {3, 6}; b.treeKinds = {"palm", "fig", "fig"};
        b.flowers = {"hibiscus", "bird", "daisy"};
        b.backdrop = {"#5f8c63", "#3f7448", "#4c3a2b", "jungle"};
        v.push_back(b);
    }
    return v;
}

static std::vector<Species> makeSpecies() {
    std::vector<Species> v;
    auto add = [&](Species s) { v.push_back(std::move(s)); };
    {
        Species s; s.key = "lasius"; s.name = "Black Garden Ant"; s.latin = "Lasius niger";
        s.colors = {"#211d1c", "#2a2523", "#2f2a27", "#171312"};
        s.size = 1.0; s.speed = 1.0; s.eggRate = 1.0; s.dig = 1.0; s.strength = 1.0; s.lifespan = {40, 70};
        s.seedBonus = 1.0; s.rafting = false; s.droughtTol = 0.5; s.coldTol = 0.7; s.aggression = 0.4;
        s.biomes = {{"meadow", 5}, {"forest", 3}, {"prairie", 3}, {"mediterranean", 2}, {"scrub", 1}, {"tropical", 1}};
        s.blurb = "Hardy, balanced and adaptable. Farms aphids for honeydew.";
        add(s);
    }
    {
        Species s; s.key = "messor"; s.name = "Mediterranean Harvester"; s.latin = "Messor barbarus";
        s.colors = {"#7e2616", "#3c1d15", "#1d1715", "#160f0d"};
        s.size = 1.1; s.speed = 0.95; s.eggRate = 0.9; s.dig = 1.1; s.strength = 1.1; s.lifespan = {45, 80};
        s.seedBonus = 1.6; s.rafting = false; s.droughtTol = 0.8; s.coldTol = 0.4; s.aggression = 0.5;
        s.biomes = {{"mediterranean", 6}, {"scrub", 4}, {"prairie", 2}, {"meadow", 1}};
        s.blurb = "Seed specialists with big-headed majors that crack grain. Builds large granaries.";
        add(s);
    }
    {
        Species s; s.key = "formica"; s.name = "Red Wood Ant"; s.latin = "Formica rufa";
        s.colors = {"#5b2a1b", "#a8492b", "#201a18", "#2a1b15"};
        s.size = 1.15; s.speed = 1.1; s.eggRate = 1.1; s.dig = 0.9; s.strength = 1.35; s.lifespan = {40, 70};
        s.seedBonus = 0.8; s.rafting = false; s.droughtTol = 0.4; s.coldTol = 0.9; s.aggression = 0.9;
        s.biomes = {{"forest", 6}, {"meadow", 2}, {"prairie", 1}};
        s.blurb = "Aggressive hunters that spray formic acid. Strong in fights, love forests.";
        add(s);
    }
    {
        Species s; s.key = "camponotus"; s.name = "Carpenter Ant"; s.latin = "Camponotus herculeanus";
        s.colors = {"#1a1616", "#3a1d17", "#1b1717", "#120e0d"};
        s.size = 1.35; s.speed = 0.9; s.eggRate = 0.7; s.dig = 0.85; s.strength = 1.6; s.lifespan = {60, 100};
        s.seedBonus = 0.8; s.rafting = false; s.droughtTol = 0.6; s.coldTol = 0.8; s.aggression = 0.5;
        s.biomes = {{"forest", 5}, {"meadow", 2}, {"tropical", 2}};
        s.blurb = "Big and long-lived, slow-growing colonies. Workers are tough fighters.";
        add(s);
    }
    {
        Species s; s.key = "solenopsis"; s.name = "Fire Ant"; s.latin = "Solenopsis invicta";
        s.colors = {"#7a3b1f", "#83411f", "#3d2016", "#4a2716"};
        s.size = 0.85; s.speed = 1.05; s.eggRate = 1.5; s.dig = 1.15; s.strength = 1.15; s.lifespan = {25, 45};
        s.seedBonus = 1.0; s.rafting = true; s.droughtTol = 0.6; s.coldTol = 0.2; s.aggression = 1.0;
        s.biomes = {{"tropical", 6}, {"prairie", 3}, {"scrub", 2}, {"mediterranean", 1}};
        s.blurb = "Explosive growth and painful stings. Survives floods by forming living rafts.";
        add(s);
    }
    {
        Species s; s.key = "pogonomyrmex"; s.name = "Red Harvester Ant"; s.latin = "Pogonomyrmex barbatus";
        s.colors = {"#8f341a", "#9a3c1e", "#7a2d17", "#5e2412"};
        s.size = 1.1; s.speed = 1.0; s.eggRate = 0.85; s.dig = 1.25; s.strength = 1.25; s.lifespan = {50, 90};
        s.seedBonus = 1.4; s.rafting = false; s.droughtTol = 1.0; s.coldTol = 0.4; s.aggression = 0.7;
        s.biomes = {{"scrub", 6}, {"prairie", 3}, {"mediterranean", 2}};
        s.blurb = "Desert harvesters that dig very deep nests and clear the ground around them.";
        add(s);
    }
    return v;
}

const std::vector<Biome>& biomes() { static const auto v = makeBiomes(); return v; }
const std::vector<Species>& speciesList() { static const auto v = makeSpecies(); return v; }

int biomeIndex(const std::string& key) {
    const auto& b = biomes();
    for (size_t i = 0; i < b.size(); i++) if (b[i].key == key) return int(i);
    return -1;
}
int speciesIndex(const std::string& key) {
    const auto& s = speciesList();
    for (size_t i = 0; i < s.size(); i++) if (s[i].key == key) return int(i);
    return -1;
}

int pickSpecies(Rng& rng, const std::string& biomeKey) {
    std::vector<double> w;
    for (const auto& sp : speciesList()) {
        double v = 0;
        for (const auto& [k, val] : sp.biomes) if (k == biomeKey) v = val;
        w.push_back(v ? v : 0.25);   // JS: (weight || 0.25)
    }
    return int(rng.weighted(w));
}

} // namespace ant
