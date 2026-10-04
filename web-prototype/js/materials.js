'use strict';
// Materials: ids, physical properties, colour palettes and the render lookup table.
(function (AS) {
  const M = AS.M = {
    AIR: 0, TOPSOIL: 1, LOAM: 2, SAND: 3, CLAY: 4, GRAVEL: 5, BEDROCK: 6, ROCK: 7,
    WATER: 8, LOOSE: 9, FOOD: 10, CORPSE: 11, WASTE: 12, SNOW: 13, ICE: 14, LITTER: 15, ROOT: 16,
  };
  const N = AS.MAT_COUNT = 17;
  AS.MAT_NAMES = ['Air', 'Topsoil', 'Loam', 'Sand', 'Clay', 'Gravel', 'Bedrock', 'Rock', 'Water',
    'Loose soil', 'Food', 'Dead ant', 'Mold & waste', 'Snow', 'Ice', 'Leaf litter', 'Root'];

  // Food sub-types (stored in world.sub for FOOD cells)
  const F = AS.FOOD = { SEED: 0, BERRY: 1, INSECT: 2, HONEY: 3, GRAIN: 4, WORM: 5 };
  AS.FOOD_NAMES = ['Seed', 'Fruit', 'Insect', 'Honeydew', 'Grain', 'Worm'];
  AS.FOOD_VALUE = [2, 3, 4, 2, 2, 4];

  const P = AS.MP = {
    solid: new Uint8Array(N),
    granular: new Uint8Array(N),
    soil: new Uint8Array(N),      // static soil with moisture + collapse
    moistHold: new Uint8Array(N), // carries moisture value
    dig: new Uint16Array(N),      // ticks for one ant to dig; 0 = undiggable
    perm: new Float32Array(N),    // permeability 0..1
    fieldCap: new Uint8Array(N),  // moisture held against gravity
    stab: new Float32Array(N),    // base collapse chance per moisture pass
    erode: new Float32Array(N),   // erodibility by flowing water
    slide: new Float32Array(N),   // granular slide chance (angle of repose)
  };
  for (let m = 0; m < N; m++) P.solid[m] = (m !== M.AIR && m !== M.WATER) ? 1 : 0;
  for (const m of [M.LOOSE, M.FOOD, M.CORPSE, M.WASTE, M.SNOW, M.LITTER]) P.granular[m] = 1;
  for (const m of [M.TOPSOIL, M.LOAM, M.SAND, M.CLAY, M.GRAVEL]) { P.soil[m] = 1; P.moistHold[m] = 1; }
  P.moistHold[M.LOOSE] = 1;

  const set = (arr, obj) => { for (const k in obj) arr[M[k]] = obj[k]; };
  set(P.dig, { TOPSOIL: 40, LOAM: 50, SAND: 26, CLAY: 120, GRAVEL: 90, LOOSE: 10, FOOD: 6, CORPSE: 6, WASTE: 6, SNOW: 8, LITTER: 8, ICE: 220 });
  set(P.perm, { TOPSOIL: 0.45, LOAM: 0.35, SAND: 0.9, CLAY: 0.04, GRAVEL: 1.0, LOOSE: 0.7, LITTER: 0.8, SNOW: 0.5 });
  set(P.fieldCap, { TOPSOIL: 150, LOAM: 140, SAND: 55, CLAY: 205, GRAVEL: 25, LOOSE: 90 });
  set(P.stab, { SAND: 2.6e-5, GRAVEL: 2.2e-5, LOAM: 9e-6, TOPSOIL: 6e-6, CLAY: 1.5e-6 });
  set(P.erode, { SAND: 1, GRAVEL: 0.4, LOAM: 0.5, TOPSOIL: 0.35, CLAY: 0.04, LOOSE: 1.6, LITTER: 1.2 });
  set(P.slide, { LOOSE: 0.85, FOOD: 0.6, CORPSE: 0.7, WASTE: 0.7, SNOW: 0.35, LITTER: 0.3 });

  // ---- Palettes (4 shades each, dark -> light) ---------------------------
  // Visual ids: 0 = tunnel background, 1..16 = materials, 20+soil = loose soil, 30+food = food types
  const V = AS.VIS = { TUNNEL: 0, LOOSE_BASE: 20, FOOD_BASE: 30, COUNT: 40 };
  const PAL = AS.PALETTE = new Array(V.COUNT);
  PAL[V.TUNNEL] = ['#40281a', '#452c1d', '#4a3020', '#4f3423'];
  PAL[M.TOPSOIL] = ['#7c5c40', '#866548', '#906e50', '#9a7858'];
  PAL[M.LOAM] = ['#b18c66', '#ba956e', '#c29e77', '#caa780'];
  PAL[M.SAND] = ['#d2ae78', '#d8b581', '#debd8a', '#e4c594'];
  PAL[M.CLAY] = ['#bd7a51', '#c4835a', '#cb8c63', '#d2966d'];
  PAL[M.GRAVEL] = ['#8a8172', '#9c9282', '#a89e8d', '#b4aa98'];
  PAL[M.BEDROCK] = ['#57534f', '#605b57', '#69645f', '#726c67'];
  PAL[M.ROCK] = ['#5e5e63', '#76767c', '#8f8f95', '#a9a9ae'];
  PAL[M.WATER] = ['#2c639c', '#336ca6', '#3a76b0', '#4282bd'];
  PAL[M.FOOD] = ['#b38f36', '#c9a13f', '#d6af4a', '#e2bd57'];
  PAL[M.CORPSE] = ['#211913', '#2b211b', '#33271f', '#3b2d24'];
  PAL[M.WASTE] = ['#5d6849', '#6b7656', '#7a8566', '#86916f'];
  PAL[M.SNOW] = ['#d9e3eb', '#e5edf3', '#eff4f8', '#f9fbfd'];
  PAL[M.ICE] = ['#93bfdb', '#a3cbe4', '#b2d6ec', '#c1e0f2'];
  PAL[M.LITTER] = ['#86441f', '#a35a26', '#bf7a2e', '#9a6a2a'];
  PAL[M.ROOT] = ['#4f3523', '#5a3e28', '#654630', '#704f37'];
  // Loose soil: slightly lighter, crumbly version of the source soil
  for (const m of [M.TOPSOIL, M.LOAM, M.SAND, M.CLAY, M.GRAVEL]) {
    PAL[V.LOOSE_BASE + m] = PAL[m].map((h, i) => {
      const c = AS.shadeRgb(AS.hexRgb(h), i % 2 ? 1.07 : 0.93);
      return '#' + c.map((v) => Math.round(v).toString(16).padStart(2, '0')).join('');
    });
  }
  PAL[V.FOOD_BASE + F.SEED] = ['#b38f36', '#c9a13f', '#d6af4a', '#e2bd57'];
  PAL[V.FOOD_BASE + F.BERRY] = ['#9c1f2a', '#b52834', '#cc3a44', '#dd545c'];
  PAL[V.FOOD_BASE + F.INSECT] = ['#2f3a1c', '#3d4a24', '#4d5a2c', '#606d38'];
  PAL[V.FOOD_BASE + F.HONEY] = ['#c47e18', '#d98e1f', '#e59e2a', '#efae38'];
  PAL[V.FOOD_BASE + F.GRAIN] = ['#cfb67c', '#d8c088', '#e0c993', '#e8d29e'];
  PAL[V.FOOD_BASE + F.WORM] = ['#b06463', '#c97b7b', '#d48a88', '#de9995'];

  AS.visualId = function (m, sub) {
    if (m === M.LOOSE) return V.LOOSE_BASE + (P.soil[sub] ? sub : M.SAND);
    if (m === M.FOOD) return V.FOOD_BASE + (sub <= 5 ? sub : 0);
    return m;
  };

  // ---- Lookup table: [vis][shade4][moist8][rim2][depth8] -> uint32 colour
  AS.buildColorLUT = function () {
    const lut = new Uint32Array(V.COUNT * 4 * 8 * 2 * 8);
    for (let v = 0; v < V.COUNT; v++) {
      const pal = PAL[v];
      if (!pal) continue;
      const wetting = v === V.TUNNEL || P.moistHold[v] || (v >= V.LOOSE_BASE && v < V.FOOD_BASE);
      for (let s = 0; s < 4; s++) {
        const base = AS.hexRgb(pal[s]);
        for (let mo = 0; mo < 8; mo++) {
          const w = wetting ? mo / 7 : 0;
          for (let r = 0; r < 2; r++) {
            for (let d = 0; d < 8; d++) {
              const f = (1 - 0.26 * w) * (r ? 0.74 : 1) * (1 - 0.2 * d / 7);
              const rr = base[0] * f * (1 - 0.1 * w);
              const gg = base[1] * f * (1 - 0.05 * w);
              const bb = base[2] * f * (1 + 0.04 * w);
              lut[((((v * 4 + s) * 8 + mo) * 2 + r) * 8) + d] = AS.rgb(
                AS.clamp(rr, 0, 255), AS.clamp(gg, 0, 255), AS.clamp(bb, 0, 255));
            }
          }
        }
      }
    }
    return lut;
  };

  // Cell flags
  AS.FLAG = { PLAN: 1, REINF: 2, CHAMBER: 4, ENTRANCE: 8, PLUG: 16 };
})(window.AS);
