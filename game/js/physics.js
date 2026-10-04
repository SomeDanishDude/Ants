'use strict';
// Cellular physics: falling grains, flowing water, soil moisture, seepage, erosion and cave-ins.
(function (AS) {
  const M = AS.M, P = AS.MP;
  const AIR = M.AIR, WATER = M.WATER, LOOSE = M.LOOSE;
  const DYN = new Uint8Array(AS.MAT_COUNT);
  DYN[WATER] = 1;
  for (let m = 0; m < AS.MAT_COUNT; m++) if (P.granular[m]) DYN[m] = 2;

  const MOIST_DIV = 16;     // each soil cell gets a moisture update every 16 ticks
  const ABSORB = 56;        // moisture added when a water cell soaks into soil
  const DISP = 4;           // horizontal water flow per tick

  class Physics {
    constructor(sim) {
      this.sim = sim;
      this.world = sim.world;
      this.run = new Uint8Array(this.world.CW * this.world.CH);
      this.tickN = 0;
      this.collapses = 0;         // running count (for alerts)
      this.recentCollapses = 0;
      this.collapseMul = 1;
      this.seasonalWT = 0;
    }

    step() {
      const w = this.world, W = w.W, H = w.H, CW = w.CW, CH = w.CH;
      const chunk = w.chunk, run = this.run;
      const mat = w.mat;
      this.tickN++;
      const sv = (this.tickN & 255) || 1;
      this.sv = sv;
      for (let c = 0; c < chunk.length; c++) {
        if (chunk[c] > 0) { run[c] = 1; chunk[c]--; } else run[c] = 0;
      }
      const t = this.tickN;
      for (let cy = CH - 1; cy >= 0; cy--) {
        let any = false;
        const rowBase = cy * CW;
        for (let cx = 0; cx < CW; cx++) if (run[rowBase + cx]) { any = true; break; }
        if (!any) continue;
        const yTop = cy * 32, yBot = Math.min(H - 1, yTop + 31);
        for (let y = yBot; y >= yTop; y--) {
          const ltr = ((y ^ t) & 1) === 0;
          for (let k = 0; k < CW; k++) {
            const cx = ltr ? k : CW - 1 - k;
            if (!run[rowBase + cx]) continue;
            const xs = cx * 32, xe = Math.min(W, xs + 32);
            const row = y * W;
            if (ltr) {
              for (let x = xs; x < xe; x++) {
                const i = row + x, d = DYN[mat[i]];
                if (d && w.stamp[i] !== sv) { if (d === 1) this.water(i, x, y); else this.grain(i, x, y); }
              }
            } else {
              for (let x = xe - 1; x >= xs; x--) {
                const i = row + x, d = DYN[mat[i]];
                if (d && w.stamp[i] !== sv) { if (d === 1) this.water(i, x, y); else this.grain(i, x, y); }
              }
            }
          }
        }
      }
      this.moisturePass();
    }

    move(i, j) {
      const w = this.world, mat = w.mat, sub = w.sub, moist = w.moist;
      const m = mat[i], s = sub[i], mo = moist[i];
      mat[i] = mat[j]; sub[i] = sub[j]; moist[i] = moist[j];
      mat[j] = m; sub[j] = s; moist[j] = mo;
      w.stamp[j] = this.sv;
      w.stamp[i] = this.sv;
      w.wakeI(i); w.wakeI(j);
      if (i >= w.W) w.wakeI(i - w.W);
      w.version++;
    }

    grain(i, x, y) {
      const w = this.world, W = w.W, mat = w.mat;
      if (y >= w.H - 1) return;
      const b = i + W, mb = mat[b];
      if (mb === AIR) { this.move(i, b); return; }
      if (mb === WATER) { if (Math.random() < 0.45) this.move(i, b); return; }
      const m = mat[i];
      let slide = P.slide[m];
      if (m === LOOSE) {
        const mo = w.moist[i];
        slide = mo < 40 ? 0.85 : mo < 170 ? 0.22 : mo < 220 ? 0.5 : 0.95;
      }
      if (Math.random() > slide) return;
      const dir = Math.random() < 0.5 ? -1 : 1;
      for (let k = 0; k < 2; k++) {
        const d = k ? -dir : dir;
        const nx = x + d;
        if (nx < 0 || nx >= W) continue;
        const ms = mat[i + d], md = mat[b + d];
        if ((md === AIR || md === WATER) && (ms === AIR || ms === WATER)) { this.move(i, b + d); return; }
      }
      // saturated mud creeps sideways
      if (m === LOOSE && w.moist[i] > 228 && Math.random() < 0.12) {
        const nx = x + dir;
        if (nx >= 0 && nx < W && mat[i + dir] === AIR && P.solid[mat[b + dir]]) this.move(i, i + dir);
      }
    }

    absorb(i, j) {
      const w = this.world, m = w.mat[j];
      if (!P.moistHold[m] || w.moist[j] > 250) return false;
      if (Math.random() < P.perm[m] * 0.3) {
        w.moist[j] = Math.min(255, w.moist[j] + ABSORB);
        w.mat[i] = AIR; w.sub[i] = 0; w.moist[i] = 0;
        w.wakeI(i);
        if (i >= w.W) w.wakeI(i - w.W);
        w.version++;
        return true;
      }
      return false;
    }

    water(i, x, y) {
      const w = this.world, W = w.W, mat = w.mat, sub = w.sub;
      const H = w.H;
      if (y < H - 1) {
        const b = i + W;
        if (mat[b] === AIR) { this.move(i, b); return; }
        if (this.absorb(i, b)) return;
      }
      if (x > 0 && this.absorb(i, i - 1)) return;
      if (x < W - 1 && this.absorb(i, i + 1)) return;
      const dir = (sub[i] & 1) ? 1 : -1;
      if (y < H - 1) {
        const b = i + W;
        for (let k = 0; k < 2; k++) {
          const d = k ? -dir : dir, nx = x + d;
          if (nx < 0 || nx >= W) continue;
          if (mat[b + d] === AIR && mat[i + d] === AIR) {
            this.move(i, b + d);
            sub[b + d] = d > 0 ? 1 : 0;
            return;
          }
        }
      }
      // spread sideways
      let target = -1, tx = x;
      for (let k = 1; k <= DISP; k++) {
        const nx = x + dir * k;
        if (nx < 0 || nx >= W) break;
        const j = i + dir * k;
        if (mat[j] !== AIR) break;
        target = j; tx = nx;
        if (y < H - 1 && mat[j + W] === AIR) break;
      }
      if (target >= 0) {
        this.move(i, target);
        sub[target] = dir > 0 ? 1 : 0;
        // erosion of the bed / banks by moving water
        if (Math.random() < 0.02) this.erodeAround(tx, y);
        return;
      }
      sub[i] ^= 1;
      // evaporation from open water
      if (y > 0 && mat[i - W] === AIR && w.bg[i - W] === 0 && Math.random() < this.evapWater) {
        mat[i] = AIR; sub[i] = 0; w.wakeI(i);
      }
    }

    erodeAround(x, y) {
      const w = this.world, W = w.W;
      const cand = [[x, y + 1], [x - 1, y], [x + 1, y], [x - 1, y + 1], [x + 1, y + 1]];
      const [cx, cy] = cand[(Math.random() * cand.length) | 0];
      if (!w.inb(cx, cy)) return;
      const j = cy * W + cx, m = w.mat[j];
      if (P.soil[m] && Math.random() < P.erode[m] * 0.12 * (w.moist[j] > 200 ? 2 : 1)) {
        w.mat[j] = LOOSE; w.sub[j] = m; w.moist[j] = 255;
        w.wakeI(j); w.version++;
      }
    }

    // Slow pass over a slice of rows: drainage, diffusion, seepage, evaporation, collapse, decay.
    moisturePass() {
      const moistHold = P.moistHold, soilT = P.soil, perm = P.perm, fieldCap = P.fieldCap, solidT = P.solid;
      const sim = this.sim, w = this.world, W = w.W, H = w.H;
      const mat = w.mat, sub = w.sub, moist = w.moist, bg = w.bg;
      const phase = this.tickN % MOIST_DIV;
      const weather = sim.weather;
      const evapS = weather.evapSoil();
      this.evapWater = weather.evapWater();
      const temp = weather.temp;
      const wt = w.waterTable - this.seasonalWT;
      const cmul = this.collapseMul;
      // wet food goes mouldy in about a day (a dry-lined granary slows that a lot)
      const rotP = sim.colony && sim.colony.has('granary') ? 0.0003 : 0.0018;
      const yStart = Math.max(1, (w.minSurf || 0) - 60);
      for (let y = yStart + ((phase - yStart % MOIST_DIV + MOIST_DIV) % MOIST_DIV); y < H - 1; y += MOIST_DIV) {
        const row = y * W;
        const belowWT = y >= wt;
        for (let x = 1; x < W - 1; x++) {
          const i = row + x;
          const m = mat[i];
          if (m === AIR) continue;
          if (moistHold[m]) {
            let mo = moist[i];
            const b = i + W, mb = mat[b];
            if (belowWT) {
              mo = 255;
              // springs: groundwater pushes into open tunnels
              if ((mat[i - 1] === AIR || mat[i + 1] === AIR || mb === AIR) && Math.random() < 0.06) {
                const side = Math.random() < 0.5 ? i - 1 : i + 1;
                if (mat[side] === AIR && bg[side] === 1) { mat[side] = WATER; sub[side] = 0; w.wakeI(side); w.version++; }
                else if (mat[b] === AIR && bg[b] === 1) { mat[b] = WATER; sub[b] = 0; w.wakeI(b); w.version++; }
              }
            } else {
              const fc = fieldCap[m === LOOSE ? (soilT[sub[i]] ? sub[i] : M.SAND) : m];
              const pm = perm[m];
              if (mo > fc) {
                if (moistHold[mb]) {
                  const cap = 255 - moist[b];
                  if (cap > 0) {
                    let t = ((mo - fc) * Math.min(pm, perm[mb]) * 0.7) | 0;
                    if (t < 1) t = 1;
                    if (t > cap) t = cap;
                    moist[b] += t; mo -= t;
                  }
                } else if (mb === AIR && bg[b] === 1 && mo > 212 && Math.random() < pm * 0.12) {
                  mat[b] = WATER; sub[b] = 0; mo -= 50; w.wakeI(b); w.version++;
                }
              }
              // lateral equalisation
              const sd = ((x + this.tickN) & 1) ? 1 : -1;
              const j = i + sd, mj = mat[j];
              if (moistHold[mj]) {
                const diff = mo - moist[j];
                if (diff > 6) {
                  const t = Math.max(1, (diff * Math.min(pm, perm[mj]) * 0.5) | 0);
                  moist[j] += t; mo -= t;
                } else if (diff < -40 && moist[j] > 150) {
                  // capillary wicking from a wetter neighbour
                  const t = Math.max(1, (-diff * 0.05) | 0);
                  moist[j] -= t; mo += t;
                }
              } else if (mj === AIR && bg[j] === 1 && mo > 236 && Math.random() < pm * 0.08) {
                mat[j] = WATER; sub[j] = 0; mo -= 50; w.wakeI(j); w.version++;
              }
              // evaporation at the open surface; tunnel walls dry slowly
              const a = i - W;
              if (mat[a] === AIR) {
                if (bg[a] === 0) { if (Math.random() < evapS) mo -= 1 + (mo > 200 ? 1 : 0); }
                else if (Math.random() < 0.03) mo -= 1;
              }
              if (mo < 0) mo = 0;
            }
            moist[i] = mo;

            // cave-ins: unsupported soil, made weak by drought or saturation
            if (soilT[m] && (mb === AIR || mb === WATER)) {
              let p = P.stab[m] * cmul;
              p *= mo < 30 ? 1.0 : mo < 170 ? 0.15 : mo < 215 ? 1.2 : mo < 240 ? 10 : 60;
              const span = 1 + (solidT[mat[b - 1]] ? 0 : 1) + (solidT[mat[b + 1]] ? 0 : 1);
              p *= span === 1 ? 0.35 : span === 2 ? 0.8 : 1.3;
              if (w.flags[i] & AS.FLAG.REINF) p *= 0.35;
              if (Math.random() < p) this.collapse(i, m);
            } else if (soilT[m] && ((mat[i - 1] === AIR && bg[i - 1]) || (mat[i + 1] === AIR && bg[i + 1]))) {
              // wall slump into an open side
              if (Math.random() < P.stab[m] * cmul * 0.12 * (mo > 230 ? 40 : mo < 30 ? 1 : 0.1)) this.collapse(i, m);
            } else if (m === LOOSE && mo > (bg[i] ? 30 : 8) && mo < 210 && Math.random() < (bg[i] ? 0.0008 : 0.006)) {
              // old loose soil slowly compacts
              if (solidT[mb] && solidT[mat[b - 1]] && solidT[mat[b + 1]] && soilT[sub[i]]) {
                mat[i] = sub[i]; sub[i] = 0;
              }
            }
            continue;
          }
          // non-soil materials
          switch (m) {
            case M.SNOW:
              if (temp > 0.5 && Math.random() < 0.004 * temp) { mat[i] = WATER; w.wakeI(i); w.version++; }
              break;
            case M.ICE:
              if (temp > 0.5 && Math.random() < 0.006 * temp) { mat[i] = WATER; w.wakeI(i); w.version++; }
              break;
            case WATER:
              if (temp < -1 && bg[i] === 0 && mat[i - W] === AIR && Math.random() < 0.08) { mat[i] = M.ICE; w.version++; }
              break;
            case M.FOOD: {
              const wet = mat[i + W] === WATER || mat[i - 1] === WATER || mat[i + 1] === WATER ||
                moist[i + W] > 215 || moist[i - 1] > 225 || moist[i + 1] > 225;
              if (wet && Math.random() < rotP) { mat[i] = M.WASTE; sub[i] = 0; w.version++; }
              else if (bg[i] === 0 && sub[i] !== AS.FOOD.SEED && sub[i] !== AS.FOOD.GRAIN && Math.random() < 0.0012) {
                mat[i] = AIR; w.wakeI(i); w.version++;   // scavenged / rotted away outside
              }
              break;
            }
            case M.CORPSE:
              if (Math.random() < 0.0005) { mat[i] = bg[i] ? LOOSE : AIR; sub[i] = M.TOPSOIL; w.wakeI(i); w.version++; }
              break;
            case M.WASTE:
              if (Math.random() < 0.00025) { mat[i] = bg[i] ? LOOSE : AIR; sub[i] = M.TOPSOIL; w.wakeI(i); w.version++; }
              break;
            case M.LITTER:
              if (Math.random() < 0.0004 * (moist[i + W] > 150 ? 3 : 1)) { mat[i] = AIR; w.wakeI(i); w.version++; }
              break;
          }
        }
      }
    }

    collapse(i, m) {
      const w = this.world;
      w.mat[i] = LOOSE; w.sub[i] = m;
      w.wakeI(i); w.version++;
      this.collapses++;
      this.recentCollapses++;
      if (this.sim.storyKeeper) this.sim.storyKeeper.caveIn(i);
    }
  }
  AS.Physics = Physics;
})(window.AS);
