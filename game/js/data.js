'use strict';
// Static data: biomes (terrain + climate + vegetation) and ant species.
(function (AS) {
  AS.BIOMES = {
    meadow: {
      name: 'Temperate Meadow',
      surfAmp: 12, hillFreq: 0.0045, topsoil: [8, 16],
      layers: { LOAM: 3, SAND: 4, CLAY: 2, GRAVEL: 1 },
      lenses: 7, rocks: 1.0, waterTable: [250, 400],
      climate: {
        temps: [13, 23, 11, -3], diurnal: 7, humidity: 0.55,
        rain: [0.34, 0.24, 0.32, 0.3], storm: [0.12, 0.22, 0.12, 0.04], snow: true,
      },
      plants: { grass: 26, flower: 7, tallgrass: 2, bush: 1.2, fern: 0, succulent: 0, cactus: 0 },
      trees: [2, 4], treeKinds: ['apple', 'apple', 'oak'],
      flowers: ['daisy', 'daisy', 'buttercup', 'goldenrod', 'poppy', 'clover'],
      backdrop: { far: '#8eaa86', near: '#6c9a5f', trunk: '#5b4a3c', style: 'round' },
    },
    forest: {
      name: 'Forest Edge',
      surfAmp: 16, hillFreq: 0.005, topsoil: [14, 24],
      layers: { LOAM: 5, SAND: 2, CLAY: 3, GRAVEL: 1 },
      lenses: 8, rocks: 1.2, waterTable: [220, 360],
      climate: {
        temps: [11, 20, 10, -4], diurnal: 5, humidity: 0.72,
        rain: [0.4, 0.3, 0.42, 0.34], storm: [0.1, 0.18, 0.12, 0.05], snow: true,
      },
      plants: { grass: 14, flower: 3, tallgrass: 0.5, bush: 2.2, fern: 4, succulent: 0, cactus: 0 },
      trees: [4, 7], treeKinds: ['oak', 'birch', 'pine', 'pine', 'apple'],
      flowers: ['bluebell', 'daisy', 'foxglove', 'clover'],
      backdrop: { far: '#6f8f6c', near: '#4f7a4a', trunk: '#4a3a2e', style: 'mixed' },
    },
    scrub: {
      name: 'Dry Scrubland',
      surfAmp: 20, hillFreq: 0.006, topsoil: [3, 7],
      layers: { SAND: 7, GRAVEL: 3, CLAY: 2, LOAM: 1 },
      lenses: 6, rocks: 1.7, waterTable: [380, 480],
      climate: {
        temps: [21, 33, 22, 10], diurnal: 12, humidity: 0.2,
        rain: [0.12, 0.05, 0.12, 0.18], storm: [0.3, 0.4, 0.3, 0.2], snow: false,
      },
      plants: { grass: 7, flower: 1.5, tallgrass: 1, bush: 1.0, fern: 0, succulent: 2.2, cactus: 0.9 },
      trees: [0, 2], treeKinds: ['acacia'],
      flowers: ['poppy', 'goldenrod', 'desertmarigold'],
      backdrop: { far: '#c9a77e', near: '#a7a06a', trunk: '#6b543f', style: 'mesa' },
    },
    mediterranean: {
      name: 'Mediterranean Hills',
      surfAmp: 18, hillFreq: 0.005, topsoil: [6, 12],
      layers: { CLAY: 3, SAND: 4, LOAM: 3, GRAVEL: 2 },
      lenses: 7, rocks: 1.4, waterTable: [300, 450],
      climate: {
        temps: [17, 28, 19, 9], diurnal: 9, humidity: 0.38,
        rain: [0.28, 0.06, 0.3, 0.44], storm: [0.15, 0.2, 0.22, 0.12], snow: false,
      },
      plants: { grass: 12, flower: 6, tallgrass: 2, bush: 1.6, fern: 0, succulent: 0.8, cactus: 0 },
      trees: [1, 3], treeKinds: ['olive', 'olive', 'pine'],
      flowers: ['poppy', 'lavender', 'daisy', 'goldenrod'],
      backdrop: { far: '#a3ad87', near: '#7d8f5c', trunk: '#5e4d3c', style: 'round' },
    },
    prairie: {
      name: 'Tallgrass Prairie',
      surfAmp: 8, hillFreq: 0.003, topsoil: [16, 28],
      layers: { LOAM: 5, CLAY: 3, SAND: 2, GRAVEL: 1 },
      lenses: 6, rocks: 0.6, waterTable: [260, 420],
      climate: {
        temps: [12, 27, 11, -8], diurnal: 10, humidity: 0.45,
        rain: [0.3, 0.26, 0.22, 0.24], storm: [0.2, 0.32, 0.15, 0.06], snow: true,
      },
      plants: { grass: 22, flower: 5, tallgrass: 9, bush: 0.4, fern: 0, succulent: 0, cactus: 0 },
      trees: [0, 2], treeKinds: ['oak'],
      flowers: ['goldenrod', 'coneflower', 'daisy', 'lavender'],
      backdrop: { far: '#a9b48a', near: '#8fa166', trunk: '#5b4a3c', style: 'flat' },
    },
    tropical: {
      name: 'Tropical Clearing',
      surfAmp: 14, hillFreq: 0.005, topsoil: [10, 20],
      layers: { CLAY: 5, LOAM: 3, SAND: 2, GRAVEL: 1 },
      lenses: 7, rocks: 0.8, waterTable: [200, 330],
      climate: {
        temps: [27, 29, 27, 25], diurnal: 6, humidity: 0.85,
        rain: [0.45, 0.55, 0.45, 0.3], storm: [0.25, 0.35, 0.25, 0.15], snow: false,
      },
      plants: { grass: 16, flower: 5, tallgrass: 3, bush: 2.5, fern: 3, succulent: 0, cactus: 0 },
      trees: [3, 6], treeKinds: ['palm', 'fig', 'fig'],
      flowers: ['hibiscus', 'bird', 'daisy'],
      backdrop: { far: '#5f8c63', near: '#3f7448', trunk: '#4c3a2b', style: 'jungle' },
    },
  };

  AS.SPECIES = {
    lasius: {
      name: 'Black Garden Ant', latin: 'Lasius niger',
      colors: { head: '#211d1c', thorax: '#2a2523', gaster: '#2f2a27', legs: '#171312' },
      size: 1.0, speed: 1.0, eggRate: 1.0, dig: 1.0, strength: 1.0, lifespan: [40, 70],
      seedBonus: 1.0, rafting: false, droughtTol: 0.5, coldTol: 0.7, aggression: 0.4,
      biomes: { meadow: 5, forest: 3, prairie: 3, mediterranean: 2, scrub: 1, tropical: 1 },
      blurb: 'Hardy, balanced and adaptable. Farms aphids for honeydew.',
    },
    messor: {
      name: 'Mediterranean Harvester', latin: 'Messor barbarus',
      colors: { head: '#7e2616', thorax: '#3c1d15', gaster: '#1d1715', legs: '#160f0d' },
      size: 1.1, speed: 0.95, eggRate: 0.9, dig: 1.1, strength: 1.1, lifespan: [45, 80],
      seedBonus: 1.6, rafting: false, droughtTol: 0.8, coldTol: 0.4, aggression: 0.5,
      biomes: { mediterranean: 6, scrub: 4, prairie: 2, meadow: 1 },
      blurb: 'Seed specialists with big-headed majors that crack grain. Builds large granaries.',
    },
    formica: {
      name: 'Red Wood Ant', latin: 'Formica rufa',
      colors: { head: '#5b2a1b', thorax: '#a8492b', gaster: '#201a18', legs: '#2a1b15' },
      size: 1.15, speed: 1.1, eggRate: 1.1, dig: 0.9, strength: 1.35, lifespan: [40, 70],
      seedBonus: 0.8, rafting: false, droughtTol: 0.4, coldTol: 0.9, aggression: 0.9,
      biomes: { forest: 6, meadow: 2, prairie: 1 },
      blurb: 'Aggressive hunters that spray formic acid. Strong in fights, love forests.',
    },
    camponotus: {
      name: 'Carpenter Ant', latin: 'Camponotus herculeanus',
      colors: { head: '#1a1616', thorax: '#3a1d17', gaster: '#1b1717', legs: '#120e0d' },
      size: 1.35, speed: 0.9, eggRate: 0.7, dig: 0.85, strength: 1.6, lifespan: [60, 100],
      seedBonus: 0.8, rafting: false, droughtTol: 0.6, coldTol: 0.8, aggression: 0.5,
      biomes: { forest: 5, meadow: 2, tropical: 2 },
      blurb: 'Big and long-lived, slow-growing colonies. Workers are tough fighters.',
    },
    solenopsis: {
      name: 'Fire Ant', latin: 'Solenopsis invicta',
      colors: { head: '#7a3b1f', thorax: '#83411f', gaster: '#3d2016', legs: '#4a2716' },
      size: 0.85, speed: 1.05, eggRate: 1.5, dig: 1.15, strength: 1.15, lifespan: [25, 45],
      seedBonus: 1.0, rafting: true, droughtTol: 0.6, coldTol: 0.2, aggression: 1.0,
      biomes: { tropical: 6, prairie: 3, scrub: 2, mediterranean: 1 },
      blurb: 'Explosive growth and painful stings. Survives floods by forming living rafts.',
    },
    pogonomyrmex: {
      name: 'Red Harvester Ant', latin: 'Pogonomyrmex barbatus',
      colors: { head: '#8f341a', thorax: '#9a3c1e', gaster: '#7a2d17', legs: '#5e2412' },
      size: 1.1, speed: 1.0, eggRate: 0.85, dig: 1.25, strength: 1.25, lifespan: [50, 90],
      seedBonus: 1.4, rafting: false, droughtTol: 1.0, coldTol: 0.4, aggression: 0.7,
      biomes: { scrub: 6, prairie: 3, mediterranean: 2 },
      blurb: 'Desert harvesters that dig very deep nests and clear the ground around them.',
    },
  };

  AS.pickSpecies = function (rng, biomeKey) {
    const w = {};
    for (const k in AS.SPECIES) w[k] = (AS.SPECIES[k].biomes[biomeKey] || 0.25);
    return rng.weighted(w);
  };
})(window.AS);
