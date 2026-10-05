'use strict';
// World grid storage + random terrain generation.
(function (AS) {
  const M = AS.M, P = AS.MP;

  class World {
    constructor(W, H) {
      this.W = W; this.H = H;
      const N = this.N = W * H;
      this.mat = new Uint8Array(N);
      this.sub = new Uint8Array(N);
      this.moist = new Uint8Array(N);
      this.shade = new Uint8Array(N);
      this.bg = new Uint8Array(N);      // 0 = sky behind, 1 = soil behind (tunnels)
      this.flags = new Uint8Array(N);
      this.stamp = new Uint8Array(N);   // physics: moved-this-tick marker
      this.pher = new Float32Array(N);  // food trail pheromone
      this.surf = new Int16Array(W);    // original ground line
      this.CS = 32;
      this.CW = Math.ceil(W / 32);
      this.CH = Math.ceil(H / 32);
      this.chunk = new Uint8Array(this.CW * this.CH);
      this.waterTable = H;
      this.surfBase = 0;
      this.version = 0;                 // bumps on any structural change (nav uses this)
    }
    idx(x, y) { return y * this.W + x; }
    inb(x, y) { return x >= 0 && y >= 0 && x < this.W && y < this.H; }
    wake(x, y) {
      const CW = this.CW;
      const cx = x >> 5, cy = y >> 5, c = cy * CW + cx;
      this.chunk[c] = 3;
      const lx = x & 31, ly = y & 31;
      if (lx === 0 && cx > 0) this.chunk[c - 1] = 3;
      else if (lx === 31 && cx < CW - 1) this.chunk[c + 1] = 3;
      if (ly === 0 && cy > 0) this.chunk[c - CW] = 3;
      else if (ly === 31 && cy < this.CH - 1) this.chunk[c + CW] = 3;
    }
    wakeI(i) { this.wake(i % this.W, (i / this.W) | 0); }
    set(i, m, s = 0) {
      this.mat[i] = m; this.sub[i] = s;
      this.wakeI(i);
      this.version++;
    }
    // first non-air cell from the top of a column
    colTop(x) {
      const W = this.W, mat = this.mat;
      let y = 0;
      while (y < this.H && mat[y * W + x] === M.AIR) y++;
      return y;
    }
    // first open-air cell at or above the original ground line (on top of mounds / snow)
    groundAir(x) {
      const W = this.W, mat = this.mat;
      let y = this.surf[x] - 1;
      while (y > 1 && mat[y * W + x] !== M.AIR) y--;
      return y;
    }
    isSolid(x, y) { return !this.inb(x, y) || P.solid[this.mat[y * this.W + x]] === 1; }
  }
  AS.World = World;

  // ---- Terrain generation -------------------------------------------------
  AS.generateTerrain = function (world, rng, biome) {
    const W = world.W, H = world.H;
    const { mat, sub, moist, shade, bg, surf } = world;
    const noise = new AS.Noise(rng.fork('terrain'));
    const base = Math.round(H * 0.27);
    world.surfBase = base;

    // Ground line: broad hills + small bumps, sometimes a gentle basin that will collect rain.
    const basin = rng.chance(0.35) ? { x: rng.range(0.15, 0.85) * W, w: rng.range(60, 160), d: rng.range(5, 12) } : null;
    const tilt = rng.range(-1, 1) * biome.surfAmp * 0.5;
    for (let x = 0; x < W; x++) {
      let s = base + noise.fbm1(x * biome.hillFreq, 4) * biome.surfAmp * 2.2
        + noise.fbm1(x * 0.035, 2, 7) * 2.2 + tilt * (x / W - 0.5);
      if (basin) {
        const t = (x - basin.x) / basin.w;
        if (Math.abs(t) < 1) s += basin.d * (0.5 + 0.5 * Math.cos(t * Math.PI));
      }
      surf[x] = Math.round(s);
    }

    // Soil strata
    const bedTop = new Int16Array(W);
    const bedBase = H - rng.range(14, 28);
    for (let x = 0; x < W; x++) bedTop[x] = Math.round(bedBase + noise.fbm1(x * 0.01, 3, 50) * 8);

    const topT = rng.range(biome.topsoil[0], biome.topsoil[1]);
    const layers = []; // { mat, top: Int16Array }
    const topLayer = new Int16Array(W);
    for (let x = 0; x < W; x++) topLayer[x] = Math.round(surf[x] + topT + noise.fbm1(x * 0.02, 2, 3) * 3);
    let cum = topT;
    let prev = -1, k = 0;
    while (cum < bedBase - base) {
      let m;
      for (let tries = 0; tries < 6; tries++) { m = M[rng.weighted(biome.layers)]; if (m !== prev) break; }
      const thick = rng.range(28, 110);
      const top = new Int16Array(W);
      const wav = rng.range(4, 14), fq = rng.range(0.006, 0.016);
      for (let x = 0; x < W; x++) {
        top[x] = Math.round(AS.lerp(surf[x], base, 0.7) + cum + noise.fbm1(x * fq, 3, 11 + k * 13.7) * wav);
        if (top[x] < topLayer[x]) top[x] = topLayer[x];
      }
      layers.push({ mat: m, top });
      cum += thick; prev = m; k++;
    }

    for (let x = 0; x < W; x++) {
      for (let y = 0; y < H; y++) {
        const i = y * W + x;
        if (y < surf[x]) { mat[i] = M.AIR; bg[i] = 0; continue; }
        bg[i] = 1;
        if (y >= bedTop[x]) { mat[i] = M.BEDROCK; continue; }
        if (y < topLayer[x]) { mat[i] = M.TOPSOIL; continue; }
        let m = layers.length ? layers[0].mat : M.LOAM;
        for (let l = 0; l < layers.length; l++) if (y >= layers[l].top[x]) m = layers[l].mat;
        mat[i] = m;
      }
    }

    // Lenses / pockets of different soil
    const lensCount = Math.round(biome.lenses * W / 1200);
    for (let n = 0; n < lensCount; n++) {
      const lm = M[rng.weighted(biome.layers)];
      const cx = rng.range(0, W), cy = rng.range(base + 30, bedBase - 20);
      const rx = rng.range(12, 48), ry = rng.range(4, 14);
      const off = rng.range(0, 100);
      for (let y = Math.floor(cy - ry - 3); y <= cy + ry + 3; y++) {
        for (let x = Math.floor(cx - rx - 3); x <= cx + rx + 3; x++) {
          if (!world.inb(x, y)) continue;
          const i = y * W + x;
          if (!P.soil[mat[i]] || mat[i] === M.TOPSOIL) continue;
          const dx = (x - cx) / rx, dy = (y - cy) / ry;
          if (dx * dx + dy * dy + noise.n2(x * 0.15 + off, y * 0.15) * 0.45 < 1) mat[i] = lm;
        }
      }
    }

    // Rocks
    const placeRock = (cx, cy, rx, ry) => {
      const off = rng.range(0, 100);
      for (let y = Math.floor(cy - ry - 2); y <= cy + ry + 2; y++) {
        for (let x = Math.floor(cx - rx - 2); x <= cx + rx + 2; x++) {
          if (!world.inb(x, y)) continue;
          const dx = (x - cx) / rx, dy = (y - cy) / ry;
          const d = dx * dx + dy * dy + noise.n2(x * 0.35 + off, y * 0.35) * 0.35;
          if (d < 1) {
            const i = y * W + x;
            if (mat[i] === M.BEDROCK) continue;
            mat[i] = M.ROCK;
            // lit from the top-left, darker towards the rim
            let l = 0.62 - dx * 0.22 - dy * 0.32 - d * 0.25 + noise.n2(x * 0.6, y * 0.6 + off) * 0.12;
            shade[i] = AS.clamp(Math.round(l * 255), 0, 255);
          }
        }
      }
    };
    const rockCount = Math.round(biome.rocks * 75 * W / 1200);
    for (let n = 0; n < rockCount; n++) {
      const r = 1.4 + Math.pow(rng.next(), 2.7) * 15;
      const cx = rng.range(0, W);
      const sy = surf[Math.min(W - 1, Math.max(0, Math.floor(cx)))];
      const cy = sy + 10 + Math.pow(rng.next(), 0.75) * (bedBase - sy - 10);
      placeRock(cx, cy, r * rng.range(0.9, 1.5), r * rng.range(0.6, 1.0));
    }
    const surfaceRocks = Math.round(rng.range(0, 3.5) * biome.rocks);
    world.surfaceRocks = [];
    for (let n = 0; n < surfaceRocks; n++) {
      const x = rng.range(20, W - 20), r = rng.range(3, 9);
      placeRock(x, surf[Math.floor(x)] + r * 0.3, r * 1.4, r);
      world.surfaceRocks.push(x);
    }

    // Groundwater + initial moisture
    const wt = Math.round(base + rng.range(biome.waterTable[0], biome.waterTable[1]));
    world.waterTable = Math.min(wt, bedBase + 40);
    const hum = biome.climate.humidity;
    for (let x = 0; x < W; x++) {
      for (let y = surf[x]; y < H; y++) {
        const i = y * W + x;
        const m = mat[i];
        if (!P.moistHold[m]) continue;
        let v = P.fieldCap[m] * (0.35 + hum * 0.6);
        const toWT = world.waterTable - y;
        if (toWT <= 0) v = 255;
        else if (toWT < 30) v = AS.lerp(255, v, toWT / 30);
        moist[i] = AS.clamp(Math.round(v + rng.range(-8, 8)), 0, 255);
      }
    }

    // Per-cell texture variation (rocks already have lighting baked in)
    const sInt = rng.u32() & 0xffff;
    for (let y = 0; y < H; y++) {
      for (let x = 0; x < W; x++) {
        const i = y * W + x;
        if (mat[i] !== M.ROCK) {
          let h = AS.hash2(x, y, sInt) & 255;
          // subtle horizontal banding for sedimentary feel
          if (P.soil[mat[i]] && ((AS.hash2(x >> 3, y, sInt + 1) & 15) === 0)) h = h >> 1;
          shade[i] = h;
        }
      }
    }
    world.layers = layers;
    world.bedTop = bedTop;
  };
})(window.AS);
