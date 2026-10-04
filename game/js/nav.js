'use strict';
// Navigation: breadth-first "flow fields" over walkable cells (air touching a surface).
// Ants simply walk downhill on the field for their current goal.
(function (AS) {
  const M = AS.M, P = AS.MP, SOLID = P.solid;
  const F = AS.F = { OUT: 0, FOOD: 1, BROOD: 2, QUEEN: 3, MIDDEN: 4, DIG: 5, NEST: 6, TRASH: 7, THREAT: 8, PICKUP: 9, DUMP: 10, GRAIN: 11, EDGE_L: 12, EDGE_R: 13 };
  AS.F_NAMES = ['out', 'food', 'brood', 'queen', 'midden', 'dig', 'nest', 'trash', 'threat', 'pickup', 'dump', 'grain', 'edgeL', 'edgeR'];
  const NF = 14;
  const UNREACH = 65534;

  AS.navWalkable = function (w, i) {
    const mat = w.mat;
    if (mat[i] !== M.AIR) return false;
    const W = w.W;
    // (small creatures can also stand on a water surface)
    return SOLID[mat[i - 1]] === 1 || SOLID[mat[i + 1]] === 1 || SOLID[mat[i - W]] === 1 || SOLID[mat[i + W]] === 1 || mat[i + W] === M.WATER ||
      SOLID[mat[i - W - 1]] === 1 || SOLID[mat[i - W + 1]] === 1 || SOLID[mat[i + W - 1]] === 1 || SOLID[mat[i + W + 1]] === 1 ||
      // an ant is long enough to bridge a narrow gap (e.g. straight across a nest entrance hole)
      (SOLID[mat[i + W - 2]] === 1 && SOLID[mat[i + W + 2]] === 1);
  };

  AS.wetNear = function (w, i) {
    const mat = w.mat, W = w.W;
    return mat[i] === M.WATER || mat[i + W] === M.WATER || mat[i - 1] === M.WATER || mat[i + 1] === M.WATER || mat[i - W] === M.WATER;
  };

  const DX = [-1, 0, 1, -1, 1, -1, 0, 1];
  const DY = [-1, -1, -1, 0, 0, 1, 1, 1];

  class Nav {
    constructor(sim) {
      this.sim = sim;
      const N = sim.world.N;
      this.fields = [];
      for (let f = 0; f < NF; f++) this.fields.push(new Uint16Array(N).fill(65535));
      this.q = new Int32Array(N);
      this.order = [F.OUT, F.DIG, F.FOOD, F.GRAIN, F.BROOD, F.PICKUP, F.QUEEN, F.TRASH, F.EDGE_L, F.NEST, F.MIDDEN, F.THREAT, F.DIG, F.GRAIN, F.DUMP, F.EDGE_R, F.OUT];
      this.k = 0;
      this.pending = 0;
      this.tickCount = 0;
      this.srcCount = new Int32Array(NF);
      this.computeAll();
    }

    tick() {
      this.tickCount++;
      if ((this.tickCount & 3) === 0) this.pending++;
    }

    // called once per rendered frame
    frame() {
      const n = Math.min(this.pending, 3);
      this.pending = 0;
      for (let s = 0; s < n; s++) {
        const f = this.order[this.k++ % this.order.length];
        this.compute(f);
      }
    }

    computeAll() { for (let f = 0; f < NF; f++) this.compute(f); }

    chamberSources(types, out, dryOnly) {
      const nest = this.sim.nest, w = this.sim.world;
      let any = false;
      for (const c of nest.chambers) {
        if (!types.includes(c.type)) continue;
        for (const i of c.cells) if (AS.navWalkable(w, i) && !(dryOnly && AS.wetNear(w, i))) { out.push(i); any = true; }
      }
      return any;
    }

    sources(f) {
      const sim = this.sim, w = sim.world, W = w.W, nest = sim.nest, col = sim.colony;
      const out = [];
      switch (f) {
        case F.OUT: {
          // just above the ground line (or on top of whatever has piled up there)
          for (let x = 1; x < W - 1; x++) out.push(w.groundAir(x) * W + x);
          break;
        }
        case F.FOOD:
          if (!this.chamberSources(['food'], out)) this.chamberSources(['queen', 'rest', 'brood'], out);
          break;
        case F.BROOD:
          if (!this.chamberSources(['brood'], out, true) && !this.chamberSources(['queen', 'rest', 'food'], out, true)) this.chamberSources(['brood', 'queen'], out);
          break;
        case F.QUEEN: {
          const q = col && col.queen;
          if (q && q.alive) {
            for (let dy = -2; dy <= 2; dy++) for (let dx = -3; dx <= 3; dx++) {
              const x = q.x + dx, y = q.y + dy;
              if (w.inb(x, y)) out.push(y * W + x);
            }
          } else this.chamberSources(['queen'], out);
          break;
        }
        case F.MIDDEN:
          if (!this.chamberSources(['midden'], out)) {
            const e = nest.entrances[0];
            if (e) {
              for (let dx = 22; dx <= 34; dx++) for (const s of [-1, 1]) {
                const x = e.x + dx * s;
                if (x > 1 && x < W - 1) out.push(w.groundAir(x) * W + x);
              }
            }
          }
          break;
        case F.DIG:
          for (const i of nest.workCells) out.push(i);
          break;
        case F.NEST:
          if (!this.chamberSources(['rest', 'brood', 'queen'], out)) this.chamberSources(['food'], out);
          break;
        case F.TRASH:
          if (col) for (const i of col.trashWork) out.push(i);
          break;
        case F.THREAT:
          if (sim.creatures) for (const c of sim.creatures.list) {
            if (!c.alive || !c.threat) continue;
            for (let dy = -3; dy <= 3; dy++) for (let dx = -3; dx <= 3; dx++) {
              const x = (c.x | 0) + dx, y = (c.y | 0) + dy;
              if (w.inb(x, y)) out.push(y * W + x);
            }
          }
          break;
        case F.PICKUP:
          if (col) for (const i of col.pickupWork) out.push(i);
          break;
        case F.GRAIN: {
          // next to actual stored food items (wherever they ended up)
          if (!col) break;
          const fc = col.foodCells, n = fc.length, step = Math.max(1, Math.floor(n / 500));
          for (let k = 0; k < n; k += step) {
            const i = fc[k];
            for (let d = 0; d < 8; d++) {
              const j = i + DY[d] * W + DX[d];
              if (w.mat[j] === M.AIR) out.push(j);
            }
          }
          break;
        }
        case F.EDGE_L:
        case F.EDGE_R: {
          // the far left / right edge of the world: used for any long walk across the surface
          const xs = f === F.EDGE_L ? [1, 2, 3] : [W - 4, W - 3, W - 2];
          for (const x of xs) {
            out.push(w.groundAir(x) * W + x);
            for (let y = 1; y < w.H - 1; y++) if (w.mat[y * W + x] === M.AIR && w.bg[y * W + x] === 0) out.push(y * W + x);
          }
          break;
        }
        case F.DUMP: {
          // spoil heaps a few cells either side of each entrance (they grow into mounds)
          // Never dump uphill of the hole: the pile would slide straight back in. As a mound grows
          // taller than the entrance mouth the dump spots move outward, leaving a crater ring.
          const pop = col ? col.population : 0;
          const reach = 16 + Math.min(18, pop * 0.03);
          for (const e of nest.entrances) {
            const mouth = w.surf[e.x] - 1;
            for (const s of [-1, 1]) {
              let found = 0;
              for (let dx = 8; dx <= 90 && (dx <= reach || found < 3); dx++) {
                const x = e.x + dx * s;
                if (x <= 1 || x >= W - 1) break;
                const gy = w.groundAir(x);
                if (gy < mouth - 4) continue;
                out.push(gy * W + x);
                found++;
              }
            }
          }
          break;
        }
      }
      return out;
    }

    compute(f) {
      const w = this.sim.world, W = w.W, N = w.N, mat = w.mat;
      const dist = this.fields[f];
      dist.fill(65535);
      const q = this.q;
      let head = 0, tail = 0;
      const src = this.sources(f);
      for (let s = 0; s < src.length; s++) {
        const i = src[s];
        if (i < 0 || i >= N || dist[i] !== 65535) continue;
        if (!AS.navWalkable(w, i)) { continue; }
        dist[i] = 0; q[tail++] = i;
      }
      this.srcCount[f] = tail;
      while (head < tail) {
        const i = q[head++];
        const nd = dist[i] + 1;
        const x = i % W;
        for (let k = 0; k < 8; k++) {
          const nx = x + DX[k];
          if (nx < 0 || nx >= W) continue;
          const j = i + DY[k] * W + DX[k];
          if (j < 0 || j >= N || dist[j] !== 65535) continue;
          if (!AS.navWalkable(w, j)) { dist[j] = UNREACH; continue; }
          // no squeezing diagonally between two solid cells
          if (DX[k] !== 0 && DY[k] !== 0 && mat[i + DX[k]] !== M.AIR && mat[i + DY[k] * W] !== M.AIR) continue;
          dist[j] = nd; q[tail++] = j;
        }
      }
      // cells we marked as blocked go back to "unknown" so they are re-tested next time
      // (dist values >= UNREACH both mean unreachable to callers)
    }

    dist(f, x, y) { return this.fields[f][y * this.sim.world.W + x]; }

    // Best next cell towards the field's sources, or -1.
    step(f, x, y, rng) {
      const w = this.sim.world, W = w.W, mat = w.mat;
      const dist = this.fields[f];
      const i = y * W + x;
      let cur = dist[i];
      let best = cur >= UNREACH ? UNREACH : cur;
      let pick = -1, ties = 0;
      const start = (rng.u32() & 7);
      for (let kk = 0; kk < 8; kk++) {
        const k = (kk + start) & 7;
        const nx = x + DX[k];
        if (nx < 0 || nx >= W) continue;
        const j = i + DY[k] * W + DX[k];
        if (j < 0 || j >= w.N || mat[j] !== M.AIR) continue;
        const d = dist[j];
        if (d < best) { best = d; pick = j; ties = 1; }
        else if (d === best && pick >= 0 && d < cur) { ties++; if (rng.int(ties) === 0) pick = j; }
      }
      return pick;
    }
  }
  AS.Nav = Nav;
  AS.NAV_DX = DX; AS.NAV_DY = DY;
})(window.AS);
