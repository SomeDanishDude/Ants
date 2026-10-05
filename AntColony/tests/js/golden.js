// Golden reference harness for the C++ port.
// Paste into the web prototype's page (served by tools/serve.ps1) and call:
//   antGoldenCore()                 -> RNG / noise / hash / LUT reference values
//   antGoldenWorld(cases)           -> per-stage world/plant/nest/colony fingerprints
//   antGoldenNest(cases)            -> nest plan right after founding (no colony yet)
// The C++ AntTests computes the same FNV-1a fingerprints in the same order and must match exactly.
// This file is never loaded by the game itself; it does not modify the prototype.
(function (AS) {
  class Fnv {
    constructor() { this.h = 2166136261; }
    bytes(u8) { let h = this.h; for (let i = 0; i < u8.length; i++) { h ^= u8[i]; h = Math.imul(h, 16777619); } this.h = h >>> 0; }
    u8(v) { this.bytes([v & 255]); }
    u32(v) { const b = new Uint8Array(4); new DataView(b.buffer).setUint32(0, v >>> 0, true); this.bytes(b); }
    f64(v) { const b = new Uint8Array(8); new DataView(b.buffer).setFloat64(0, v, true); this.bytes(b); }
    str(s) { this.bytes(new TextEncoder().encode(String(s))); this.u8(0); }
    arr(ta) { this.bytes(new Uint8Array(ta.buffer, ta.byteOffset, ta.byteLength)); }
    get value() { return this.h >>> 0; }
  }
  const hx = (h) => h.value.toString(16).padStart(8, '0');
  const one = (fn) => { const h = new Fnv(); fn(h); return hx(h); };

  window.antGoldenCore = function () {
    const out = {};
    // RNG: first outputs after seeding, fork chain, derived helpers
    const r = new AS.RNG('TEST');
    out.rngState = r.getState().map((v) => v >>> 0);
    out.rngU32 = []; for (let i = 0; i < 12; i++) out.rngU32.push(r.u32());
    const r2 = new AS.RNG('SEED-1');
    const f = r2.fork('terrain');
    out.forkU32 = []; for (let i = 0; i < 6; i++) out.forkU32.push(f.u32());
    const r3 = new AS.RNG('DERIVED');
    out.derived = one((h) => {
      for (let i = 0; i < 200; i++) {
        h.f64(r3.next()); h.f64(r3.int(97)); h.f64(r3.irange(-3, 5)); h.f64(r3.range(-2.5, 7.25));
        h.u8(r3.chance(0.3) ? 1 : 0); h.f64(r3.sign()); h.f64(r3.exp(0.4));
        h.str(r3.weighted({ a: 1, b: 2.5, c: 0.5 }));
      }
    });
    const r4 = new AS.RNG([4000000000, 7, 11, 13]);
    out.arraySeedU32 = [r4.u32(), r4.u32(), r4.u32()];
    // Noise
    const n = new AS.Noise(new AS.RNG('NOISE'));
    out.noiseSamples = [[0.5, 0.25], [-3.7, 12.1], [100.33, -0.01], [7, 7]].map(([x, y]) => n.n2(x, y));
    out.noise = one((h) => {
      for (let i = 0; i < 500; i++) {
        const x = (i * 0.731) - 150, y = (i * 0.377) % 40 - 20;
        h.f64(n.n2(x, y)); h.f64(n.fbm2(x * 0.01, y * 0.02, 3)); h.f64(n.fbm1(x * 0.004, 4, 7));
      }
    });
    // hash2
    out.hash2 = one((h) => { for (let y = 0; y < 50; y++) for (let x = 0; x < 50; x++) h.u32(AS.hash2(x * 37, y * 11, 12345 + x)); });
    // colour LUT
    out.lut = one((h) => h.arr(AS.buildColorLUT()));
    return out;
  };

  function hashWorldArrays(h, w) {
    h.arr(w.mat); h.arr(w.sub); h.arr(w.moist); h.arr(w.shade); h.arr(w.bg); h.arr(w.flags); h.arr(w.surf);
    h.f64(w.waterTable); h.f64(w.surfBase); h.f64(w.minSurf ?? -1);
    for (const x of w.surfaceRocks || []) h.f64(x);
  }
  function hashPlants(h, list) {
    for (const p of list) {
      h.f64(p.id); h.str(p.kind); h.f64(p.x); h.f64(p.y); h.f64(p.seed); h.f64(p.size); h.f64(p.age);
      h.u8(p.alive ? 1 : 0); h.f64(p.foodAcc); h.str(p.tree || ''); h.str(p.flower || '');
    }
  }

  function hashNest(h, nest) {
    for (const ch of nest.chambers) { h.f64(ch.id); h.str(ch.type); h.f64(ch.cx); h.f64(ch.cy); h.f64(ch.rx); h.f64(ch.ry); for (const i of ch.cells) h.f64(i); }
    for (const e of nest.entrances) { h.f64(e.x); h.f64(e.y); }
    for (const i of nest.planned) h.f64(i);
    for (const p of nest.tunnelPts) { h.f64(p[0]); h.f64(p[1]); }
    h.f64(nest.pct); h.f64(nest.frontier.length);
  }

  // Nest founding alone: the Sim built with nest but without nav/colony/creatures/story (M1 stage of the port).
  window.antGoldenNest = function (cases) {
    const results = [];
    for (const c of cases) {
      const saved = { Nav: AS.Nav, Colony: AS.Colony, Creatures: AS.Creatures, StoryKeeper: AS.StoryKeeper };
      AS.Nav = AS.Colony = AS.Creatures = AS.StoryKeeper = undefined;
      let sim;
      try { sim = new AS.Sim({ seed: c.seed, biome: c.biome, randState: [1, 2, 3, 4] }); } finally { Object.assign(AS, saved); }
      const nest = sim.nest;
      results.push({
        seed: c.seed, biome: c.biome || null,
        nest: one((h) => hashNest(h, nest)),
        chambers: nest.chambers.map((ch) => [ch.type, ch.cx, ch.cy, ch.rx, ch.ry, ch.cells.length, ch.floorY, ch.cap]),
        entrances: nest.entrances.map((e) => [e.x, e.y, e.shaft ? e.shaft.length : 0]),
        planned: nest.planned.length, tunnelPts: nest.tunnelPts.length,
        frontier: nest.frontier.length, workCells: nest.workCells.length, pct: nest.pct, totalPlan: nest.totalPlan,
        frontierHash: one((h) => { for (const i of nest.frontier) h.f64(i); for (const i of nest.workCells) h.f64(i); }),
        flags: one((h) => h.arr(sim.world.flags)),
        chamberMap: one((h) => h.arr(nest.chamberMap)),
      });
    }
    return results;
  };

  window.antGoldenWorld = function (cases) {
    const results = [];
    for (const c of cases) {
      const res = { seed: c.seed, biome: c.biome || null };
      // --- stage 1+2: replicate the start of the Sim constructor
      const seed = c.seed.toUpperCase();
      const rng = new AS.RNG(seed);
      const biomeKey = c.biome && AS.BIOMES[c.biome] ? c.biome : rng.pick(Object.keys(AS.BIOMES));
      const spRng = rng.fork('species');
      res.biomeKey = biomeKey;
      res.speciesKey = AS.pickSpecies(spRng, biomeKey);
      const world = new AS.World(1280, 640);
      AS.generateTerrain(world, rng.fork('terrain'), AS.BIOMES[biomeKey]);
      let minS = 1e9; for (let x = 0; x < 1280; x++) minS = Math.min(minS, world.surf[x]);
      world.minSurf = minS;
      res.terrain = one((h) => hashWorldArrays(h, world));
      res.terrainParts = { mat: one((h) => h.arr(world.mat)), shade: one((h) => h.arr(world.shade)), moist: one((h) => h.arr(world.moist)), surf: one((h) => h.arr(world.surf)) };
      const plants = new AS.Plants(world);
      plants.generate(rng.fork('plants'), AS.BIOMES[biomeKey]);
      res.plants = one((h) => { hashPlants(h, plants.list); h.arr(world.mat); h.arr(world.shade); });
      res.plantCount = plants.list.length;
      res.rngAfterPlants = rng.getState().map((v) => v >>> 0);

      // --- stage 3: the full Sim with fixed runtime randomness
      const sim = new AS.Sim({ seed: c.seed, biome: c.biome, randState: [1, 2, 3, 4] });
      const w = sim.world, nest = sim.nest, col = sim.colony;
      res.sim = {
        startDay: sim.startDay, tick: sim.time.tick, weather: [sim.weather.state, sim.weather.next, sim.weather.timeLeft],
        rand: sim.rand.getState().map((v) => v >>> 0),
        world: one((h) => hashWorldArrays(h, w)),
        nest: one((h) => hashNest(h, nest)),
        chambers: nest.chambers.map((ch) => [ch.type, ch.cx, ch.cy, ch.rx, ch.ry, ch.cells.length]),
        entrances: nest.entrances.map((e) => [e.x, e.y]),
        colony: one((h) => {
          for (const a of col.ants) {
            h.f64(a.id); h.str(a.caste); h.f64(a.x); h.f64(a.y); h.f64(a.hx); h.f64(a.dir); h.f64(a.age); h.f64(a.life);
            h.f64(a.maxHp); h.f64(a.speed); h.str(a.task); h.f64(a.moveAcc); h.f64(a.wdir);
          }
          for (const b of col.brood) { h.f64(b.id); h.f64(b.stage); h.str(b.caste); h.f64(b.x); h.f64(b.y); h.f64(b.age); h.f64(b.meals); h.f64(b.cell); }
          h.f64(col.queen ? col.queen.id : 0); h.f64(col.foodUnits);
        }),
        ants: col.ants.length, brood: col.brood.length, food: col.foodUnits,
        plants: one((h) => hashPlants(h, sim.plants.list)),
      };
      // flora raster for all four seasons (+ the bounds that decide where food drops)
      res.flora = [0, 1, 2, 3].map((s) => {
        sim.plants.render(s);
        return one((h) => { h.arr(sim.plants.flora); for (const p of sim.plants.list) { const b = p.bounds || {}; h.f64(b.x0 ?? 0); h.f64(b.x1 ?? 0); h.f64(b.y0 ?? 0); h.f64(b.y1 ?? 0); } });
      });
      // render-seeded data: cloud sprites, backdrop shapes, stars
      const r = new AS.Renderer(document.createElement('canvas'));
      const rr = new AS.RNG(sim.seed + ':render');
      r.makeClouds(rr);
      r.makeBackdropShapes(rr, sim);
      res.clouds = one((h) => {
        for (const tone of r.cloudSprites) for (const cv of tone) {
          h.f64(cv.width); h.f64(cv.height);
          h.arr(cv.getContext('2d').getImageData(0, 0, cv.width, cv.height).data);
        }
      });
      res.backdrop = one((h) => {
        for (const L of r.bdShapes) {
          h.f64(L.p);
          for (const it of L.items) { h.f64(it.x); h.str(it.kind); h.f64(it.h); h.f64(it.r); h.f64(it.puffs); h.f64(it.off); }
          for (const [x, y] of L.hills) { h.f64(x); h.f64(y); }
        }
      });
      const stars = []; for (let k = 0; k < 220; k++) stars.push([rr.next(), rr.next() * 0.75, rr.next(), rr.range(0.5, 1.6)]);
      res.stars = one((h) => { for (const s of stars) for (const v of s) h.f64(v); });
      results.push(res);
    }
    return results;
  };
})(window.AS);
