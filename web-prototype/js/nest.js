'use strict';
// Nest: the colony's excavation plan (tunnels + chambers), the dig frontier and auto-expansion.
(function (AS) {
  const M = AS.M, P = AS.MP, FL = AS.FLAG;

  AS.CHAMBER_TYPES = {
    queen: { name: 'Royal chamber', color: '#e3c26b', icon: '♛' },
    brood: { name: 'Nursery', color: '#f1e9d4', icon: '◉' },
    food: { name: 'Granary', color: '#d9a93f', icon: '✦' },
    midden: { name: 'Midden', color: '#8a8f6a', icon: '✕' },
    rest: { name: 'Gallery', color: '#b59a7a', icon: '○' },
  };

  const DIGGABLE = (m) => P.dig[m] > 0;
  const BLOCKS_PLAN = (m) => m === M.ROCK || m === M.BEDROCK || m === M.ROOT;

  class Nest {
    constructor(sim) {
      this.sim = sim;
      this.world = sim.world;
      this.chamberMap = new Uint16Array(this.world.N);
      this.chambers = [];
      this.entrances = [];
      this.tunnelPts = [];       // sampled points along planned tunnels (anchor candidates)
      this.planned = [];         // indices with PLAN flag
      this.frontier = [];
      this.workCells = [];
      this.pct = 0;
      this.totalPlan = 0;
      this.dug = 0;
      this.nextId = 1;
      this.autoPlan = true;
      this.lastExpand = -1;
      this.maxDepth = 0;
      this.plugged = false;
    }

    // ---- Basic queries -------------------------------------------------
    chamberAt(x, y) {
      if (!this.world.inb(x, y)) return null;
      const id = this.chamberMap[y * this.world.W + x];
      return id ? this.byId(id) : null;
    }
    byId(id) { return this.chambers.find((c) => c.id === id) || null; }
    ofType(t) { return this.chambers.filter((c) => c.type === t && !c.removed); }
    depthAt(x, y) { return y - this.world.surf[AS.clamp(x | 0, 0, this.world.W - 1)]; }

    // ---- Founding: choose a spot and lay out the first plan ----------------
    foundColony(rng) {
      const world = this.world, W = world.W;
      let best = null, bestScore = -1e9;
      for (let k = 0; k < 40; k++) {
        const x = rng.irange(Math.round(W * 0.2), Math.round(W * 0.8));
        const s = world.surf[x];
        let score = -s * 0.8;                                    // prefer higher ground
        score -= Math.abs(world.surf[x - 6] - world.surf[x + 6]) * 2;
        for (let y = s; y < s + 60; y += 2) for (let dx = -6; dx <= 6; dx += 3) {
          const m = world.mat[y * W + x + dx];
          if (BLOCKS_PLAN(m)) score -= 6;
        }
        // keep clear of boulders sitting on the surface (ants need room to dump soil)
        for (let dx = -18; dx <= 18; dx += 2) for (let y = s - 14; y <= s + 2; y += 2) {
          if (world.mat[y * W + x + dx] === M.ROCK) score -= 3;
        }
        for (const p of this.sim.plants.list) if ((p.kind === 'tree' || p.kind === 'pine' || p.kind === 'palm' || p.kind === 'olive' || p.kind === 'acacia') && Math.abs(p.x - x) < 16) score -= 25;
        score += rng.range(0, 12);
        if (score > bestScore) { bestScore = score; best = x; }
      }
      const ex = best;
      const first = this.addEntrance(ex, rng);
      // initial shaft down to the royal chamber
      const shaft = this.steer(ex, world.surf[ex], Math.PI / 2 + rng.range(-0.35, 0.35), rng.range(30, 44), { wobble: 0.12, r: 1.6, free: 12 }, rng);
      this.commitPath(shaft, 1.6, 4);
      first.shaft = shaft;
      const end = shaft[shaft.length - 1];
      const dir = rng.sign();
      const toQueen = this.steer(end[0], end[1], dir > 0 ? 0.25 : Math.PI - 0.25, rng.range(8, 14), { wobble: 0.1, r: 1.6 }, rng);
      this.commitPath(toQueen, 1.6);
      const qe = toQueen[toQueen.length - 1];
      let q = this.tryChamber('queen', qe[0] + dir * 8, qe[1] + 1, 9, 5);
      if (!q) q = this.forceChamber('queen', qe[0] + dir * 8, qe[1] + 1, 8, 4);
      this.queenChamber = q;
      // a nursery and a granary off the shaft
      this.autoBranch('brood', rng, { from: shaft, minDepth: 18, maxDepth: 60, dir: -dir });
      this.autoBranch('food', rng, { from: shaft, minDepth: 10, maxDepth: 35 });
      this.refresh();
    }

    // dig everything planned instantly (used for an "established" start)
    excavateAll(filter) {
      const w = this.world;
      for (const i of this.planned) {
        if (filter && !filter(i)) continue;
        const m = w.mat[i];
        if (DIGGABLE(m) && P.solid[m]) { w.mat[i] = M.AIR; w.sub[i] = 0; w.moist[i] = 0; }
      }
      w.version++;
      this.refresh();
    }

    addEntrance(x, rng) {
      const e = { x, y: this.world.surf[x], id: this.entrances.length };
      this.entrances.push(e);
      return e;
    }

    // ---- Path steering ------------------------------------------------------
    // Walk from (x,y) along an angle, wobbling and steering around rocks/roots/chambers.
    steer(x, y, ang, len, opt, rng, target) {
      const world = this.world;
      const pts = [[x, y]];
      const r = opt.r || 1.1;
      for (let s = 0; s < len; s++) {
        let a = ang + rng.range(-opt.wobble, opt.wobble);
        if (target) {
          const ta = Math.atan2(target[1] - y, target[0] - x);
          a = a + angDiff(ta, a) * 0.25;
        }
        let ok = false;
        for (const off of [0, 0.35, -0.35, 0.7, -0.7, 1.05, -1.05]) {
          const aa = a + off;
          const nx = x + Math.cos(aa), ny = y + Math.sin(aa);
          if (this.clearAt(nx, ny, r + 1, pts.length > (opt.free ?? 8))) { x = nx; y = ny; ang = aa * 0.6 + ang * 0.4; ok = true; break; }
        }
        if (!ok) break;
        pts.push([x, y]);
        if (target && Math.hypot(target[0] - x, target[1] - y) < 2) break;
      }
      return pts;
    }

    // started = we are past the first few cells of the path (so stay buried and avoid chambers)
    clearAt(x, y, r, started) {
      const world = this.world, W = world.W;
      if (x < 6 || x > W - 7 || y > world.H - 10) return false;
      if (y > world.waterTable - this.sim.physics.seasonalWT - 14) return false;
      if (started && y - world.surf[x | 0] < 5) return false;
      for (let dy = -r; dy <= r; dy++) {
        for (let dx = -r; dx <= r; dx++) {
          const ix = Math.round(x + dx), iy = Math.round(y + dy);
          if (!world.inb(ix, iy)) return false;
          const i = iy * W + ix;
          if (BLOCKS_PLAN(world.mat[i])) return false;
          if (started && this.chamberMap[i]) return false;
        }
      }
      return true;
    }

    // narrowTop: the first few cells of an entrance shaft stay a small 1-2 cell hole, like a real nest
    // entrance (a wide pit would split the surface in two for walking ants)
    commitPath(pts, r, narrowTop = 0) {
      pts.forEach(([x, y], k) => this.markDisc(x, y, k < narrowTop ? 0.75 : k < narrowTop + 2 ? 1.1 : r));
      for (let k = 0; k < pts.length; k += 3) this.tunnelPts.push([pts[k][0], pts[k][1]]);
    }

    markDisc(cx, cy, r) {
      const world = this.world, W = world.W;
      for (let y = Math.floor(cy - r); y <= cy + r; y++) {
        for (let x = Math.floor(cx - r); x <= cx + r; x++) {
          if (!world.inb(x, y)) continue;
          if ((x - cx) * (x - cx) + (y - cy) * (y - cy) > r * r + 0.3) continue;
          this.markCell(y * W + x);
        }
      }
    }
    markCell(i) {
      const w = this.world;
      if (w.bg[i] === 0 && w.mat[i] === M.AIR) return;   // open sky: nothing to dig
      if (BLOCKS_PLAN(w.mat[i])) return;
      if (!(w.flags[i] & FL.PLAN)) { w.flags[i] |= FL.PLAN; this.planned.push(i); }
    }

    // Flat-floored, dome-roofed chamber
    chamberCells(cx, cy, rx, ry) {
      const cells = [];
      const W = this.world.W;
      const floor = cy + ry * 0.55;
      for (let y = Math.floor(cy - ry); y <= Math.ceil(floor); y++) {
        for (let x = Math.floor(cx - rx); x <= Math.ceil(cx + rx); x++) {
          const dx = (x - cx) / rx, dy = (y - cy) / ry;
          if (dx * dx + dy * dy <= 1 && y <= floor) cells.push(y * W + x);
        }
      }
      return cells;
    }

    tryChamber(type, cx, cy, rx, ry, opts = {}) {
      const world = this.world, W = world.W;
      cx = Math.round(cx); cy = Math.round(cy);
      if (cx - rx < 8 || cx + rx > W - 8 || cy + ry > world.waterTable - this.sim.physics.seasonalWT - 12) return null;
      if (cy - ry - world.surf[cx] < 8 && !opts.shallowOk) return null;
      const cells = this.chamberCells(cx, cy, rx, ry);
      for (const i of cells) {
        if (!world.inb(i % W, (i / W) | 0)) return null;
        if (BLOCKS_PLAN(world.mat[i])) return null;
        if (this.chamberMap[i]) return null;
        if (world.bg[i] === 0) return null;
      }
      // keep a little soil between chambers
      for (const c of this.chambers) {
        if (c.removed) continue;
        const dx = (c.cx - cx) / (c.rx + rx + 5), dy = (c.cy - cy) / (c.ry + ry + 5);
        if (dx * dx + dy * dy < 1) return null;
      }
      return this.makeChamber(type, cx, cy, rx, ry, cells, opts.player);
    }
    forceChamber(type, cx, cy, rx, ry, player) {
      const cells = this.chamberCells(Math.round(cx), Math.round(cy), rx, ry).filter((i) => i >= 0 && i < this.world.N && !this.chamberMap[i]);
      return this.makeChamber(type, Math.round(cx), Math.round(cy), rx, ry, cells, player);
    }
    makeChamber(type, cx, cy, rx, ry, cells, player) {
      const c = { id: this.nextId++, type, cx, cy, rx, ry, cells, floorY: Math.floor(cy + ry * 0.55), player: !!player, food: 0, cap: Math.round(cells.length * 0.55) };
      for (const i of cells) { this.chamberMap[i] = c.id; this.world.flags[i] |= FL.CHAMBER; this.markCell(i); }
      this.chambers.push(c);
      return c;
    }
    removeChamber(c) {
      for (const i of c.cells) { if (this.chamberMap[i] === c.id) { this.chamberMap[i] = 0; this.world.flags[i] &= ~FL.CHAMBER; } }
      c.removed = true;
      this.chambers = this.chambers.filter((k) => k !== c);
    }

    // Branch a tunnel off an existing tunnel and end it in a new chamber.
    autoBranch(type, rng, opt = {}) {
      const world = this.world;
      const size = {
        queen: [8, 10], brood: [8, 13], food: [7, 12], midden: [6, 9], rest: [8, 14],
      }[type];
      const pool = opt.from || this.tunnelPts;
      for (let attempt = 0; attempt < 24; attempt++) {
        const a = rng.pick(pool);
        if (!a) return null;
        const depth = a[1] - world.surf[a[0] | 0];
        if (opt.minDepth !== undefined && depth < opt.minDepth) continue;
        if (opt.maxDepth !== undefined && depth > opt.maxDepth) continue;
        const dir = opt.dir || rng.sign();
        const slope = rng.range(0.05, 0.6);
        const ang = dir > 0 ? slope : Math.PI - slope;
        const len = rng.range(12, 40) * (this.sim.colony && this.sim.colony.has('deep') ? 1.3 : 1);
        const path = this.steer(a[0], a[1], ang, len, { wobble: 0.14, r: 1.6 }, rng);
        if (path.length < 8) continue;
        const e = path[path.length - 1];
        const rx = rng.range(size[0], size[1]), ry = Math.max(3.5, rx * rng.range(0.42, 0.55));
        const c = this.tryChamber(type, e[0] + dir * (rx - 2), e[1] + ry * 0.2, Math.round(rx), Math.round(ry));
        if (!c) continue;
        this.commitPath(path, 1.6);
        return c;
      }
      return null;
    }

    deepen(rng) {
      const world = this.world;
      if (!this.tunnelPts.length) return false;
      // start from one of the deepest points
      const sorted = this.tunnelPts.slice().sort((a, b) => (b[1] - world.surf[b[0] | 0]) - (a[1] - world.surf[a[0] | 0]));
      const a = rng.pick(sorted.slice(0, Math.max(1, Math.ceil(sorted.length * 0.15))));
      const path = this.steer(a[0], a[1], Math.PI / 2 + rng.range(-0.6, 0.6), rng.range(22, 48), { wobble: 0.18, r: 1.6 }, rng);
      if (path.length < 10) return false;
      this.commitPath(path, 1.6);
      return true;
    }

    newEntrance(rng) {
      const world = this.world, W = world.W;
      for (let attempt = 0; attempt < 12; attempt++) {
        const base = rng.pick(this.entrances);
        const x = Math.round(base.x + rng.sign() * rng.range(45, 150));
        if (x < 30 || x > W - 30) continue;
        if (this.entrances.some((e) => Math.abs(e.x - x) < 30)) continue;
        // connect to the nearest tunnel point
        let best = null, bd = 1e9;
        for (const p of this.tunnelPts) {
          const d = Math.hypot(p[0] - x, p[1] - world.surf[x]);
          if (d < bd && p[1] - world.surf[p[0] | 0] > 12) { bd = d; best = p; }
        }
        if (!best || bd > 220) continue;
        const ang = Math.atan2(best[1] - world.surf[x], best[0] - x);
        const path = this.steer(x, world.surf[x], (ang + Math.PI / 2) / 2, bd * 1.6, { wobble: 0.12, r: 1.6, free: 14 }, rng, best);
        const end = path[path.length - 1];
        if (Math.hypot(end[0] - best[0], end[1] - best[1]) > 3) continue;
        this.commitPath(path, 1.6, 4);
        const e = this.addEntrance(x, rng);
        e.shaft = path;
        AS.story.event(this.sim, 'The colony is opening a new entrance.', { icon: '🚪', x, y: world.surf[x] - 1 });
        return true;
      }
      return false;
    }

    // ---- Periodic upkeep ---------------------------------------------------
    update() {
      this.refresh();
      const sim = this.sim;
      const hour = Math.floor(sim.time.tick / AS.HOUR_TICKS);
      if (this.autoPlan && sim.colony && hour !== this.lastExpand && (hour % 2) === 0) {
        this.lastExpand = hour;
        this.autoExpand();
      }
    }

    refresh() {
      const w = this.world, W = w.W, mat = w.mat, flags = w.flags;
      const frontier = [], work = new Set();
      let total = 0, dug = 0, maxD = 0;
      const keep = [];
      const NBo = [-W - 1, -W, -W + 1, -1, 1, W - 1, W, W + 1];
      for (const i of this.planned) {
        if (!(flags[i] & FL.PLAN)) continue;
        keep.push(i);
        const m = mat[i];
        if (BLOCKS_PLAN(m)) continue;
        total++;
        // stored food / refuse lying in the nest is not soil to dig (cleaners deal with strays)
        const stored = m === M.FOOD || m === M.CORPSE || m === M.WASTE;
        if (m === M.AIR || m === M.WATER || stored) {
          dug++;
          const d = ((i / W) | 0) - w.surf[i % W];
          if (d > maxD) maxD = d;
          continue;
        }
        if (!DIGGABLE(m)) continue;
        // frontier: touches open air
        let touches = false;
        for (let k = 0; k < 8; k++) {
          const j = i + NBo[k];
          if (j < 0 || j >= w.N) continue;
          if (mat[j] === M.AIR) { touches = true; if (AS.navWalkable(w, j)) work.add(j); }
        }
        if (touches) frontier.push(i);
      }
      this.planned = keep;
      this.frontier = frontier;
      this.workCells = Array.from(work);
      this.totalPlan = total; this.dug = dug;
      this.pct = total ? dug / total : 1;
      this.maxDepth = maxD;
      // chamber food fill
      for (const c of this.chambers) {
        if (c.type !== 'food') continue;
        let f = 0;
        for (const i of c.cells) if (mat[i] === M.FOOD) f++;
        c.food = f;
      }
    }

    autoExpand() {
      const sim = this.sim, col = sim.colony, rng = sim.rand;
      if (!col || col.dead) return;
      if (this.pct < 0.82 && this.frontier.length > 12) return;
      const pop = col.population;
      const nType = (t) => this.ofType(t).length;
      const needs = [];
      const broodN = col.brood.length;
      if (!this.ofType('queen').length) needs.push(['queen', 10]);
      if (nType('brood') < Math.max(1, Math.ceil((broodN + 12) / 45))) needs.push(['brood', 5]);
      const foods = this.ofType('food');
      const foodFull = foods.length === 0 || foods.every((c) => c.food > c.cap * 0.6);
      if (foodFull) needs.push(['food', 4]);
      if (pop > 25 && nType('midden') < 1 + Math.floor(pop / 500)) needs.push(['midden', 3]);
      if (nType('rest') < Math.floor(pop / 90)) needs.push(['rest', 2]);
      needs.sort((a, b) => b[1] - a[1]);
      let did = false;
      for (const [t] of needs) {
        const depthR = {
          queen: [30, 160], brood: [20, 170], food: [10, 110], midden: [15, 200], rest: [15, 260],
        }[t];
        const deep = col.has('deep') ? 1.6 : 1;
        if (this.autoBranch(t, rng, { minDepth: depthR[0], maxDepth: depthR[1] * deep })) { did = true; break; }
      }
      if (!did && (needs.length || this.pct > 0.95)) {
        const maxDepthAllowed = 140 + pop * 0.25 * (col.has('deep') ? 1.8 : 1);
        if (this.maxDepth < maxDepthAllowed && rng.chance(0.6)) did = this.deepen(rng);
      }
      const entrCap = col.has('deep') ? 6 : 4;
      if (pop > 130 * this.entrances.length && this.entrances.length < entrCap && rng.chance(0.5)) this.newEntrance(rng);
    }

    // ---- Player designations ------------------------------------------------
    designate(cx, cy, r, on) {
      const w = this.world, W = w.W;
      for (let y = Math.floor(cy - r); y <= cy + r; y++) {
        for (let x = Math.floor(cx - r); x <= cx + r; x++) {
          if (!w.inb(x, y) || (x - cx) ** 2 + (y - cy) ** 2 > r * r + 0.3) continue;
          const i = y * W + x;
          if (on) { this.markCell(i); continue; }
          const c = this.chamberMap[i] ? this.chamberAt(x, y) : null;
          if (c) {
            if (c.type === 'queen' && this.ofType('queen').length < 2) continue; // never erase the only royal chamber
            for (const k of c.cells) w.flags[k] &= ~FL.PLAN;
            this.removeChamber(c);
          } else w.flags[i] &= ~FL.PLAN;
        }
      }
      if (on && w.inb(cx | 0, cy | 0) && w.bg[(cy | 0) * W + (cx | 0)]) this.tunnelPts.push([cx, cy]);
    }

    // ---- Storm plugging --------------------------------------------------
    plugEntrances() {
      if (this.plugged) return;
      const w = this.world, W = w.W;
      this.plugged = true;
      for (const e of this.entrances) {
        e.plug = [];
        const top = w.colTop(e.x);
        for (let dy = 0; dy < 4; dy++) for (let dx = -1; dx <= 1; dx++) {
          const x = e.x + dx, y = w.surf[e.x] + dy;
          if (!w.inb(x, y)) continue;
          const i = y * W + x;
          if (w.mat[i] === M.AIR && w.bg[i] === 1) {
            w.set(i, M.LOOSE, M.TOPSOIL);
            w.flags[i] |= FL.PLUG;
            w.flags[i] &= ~FL.PLAN;
            e.plug.push(i);
          }
        }
        void top;
      }
    }
    unplugEntrances() {
      if (!this.plugged) return;
      this.plugged = false;
      for (const e of this.entrances) {
        for (const i of e.plug || []) { this.world.flags[i] |= FL.PLAN; this.world.flags[i] &= ~FL.PLUG; if (!this.planned.includes(i)) this.planned.push(i); }
        e.plug = [];
      }
    }
  }

  function angDiff(a, b) { let d = a - b; while (d > Math.PI) d -= Math.PI * 2; while (d < -Math.PI) d += Math.PI * 2; return d; }

  AS.Nest = Nest;
})(window.AS);
