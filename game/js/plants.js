'use strict';
// Procedural pixel-art vegetation: generation, seasonal rendering, roots and food drops.
(function (AS) {
  const M = AS.M, P = AS.MP, F = AS.FOOD;
  const cache = new Map();
  const C = (hex) => { let v = cache.get(hex); if (v === undefined) { v = AS.hexU32(hex); cache.set(hex, v); } return v; };

  const GRASS = {
    0: ['#4c8733', '#5f9d3e', '#76b34b', '#90c65d'],
    1: ['#447d2e', '#578f38', '#6ba544', '#82b953'],
    2: ['#7f7a35', '#968c3d', '#ad9e48', '#c2b259'],
    3: ['#6e6447', '#7f7452', '#8f845e', '#9f9469'],
    mild: ['#4d7a33', '#5f8c3c', '#729f47', '#86b154'],
  };
  const LEAF = {
    0: ['#3b7530', '#4a8b37', '#5fa141', '#7aba53'],
    1: ['#2d652c', '#3b7a33', '#4f903c', '#66a647'],
    2: ['#8a4a1f', '#b0622a', '#cf8a35', '#e2b04a'],
    2.5: ['#7a2a1f', '#9e3a28', '#c0533a', '#d8764a'],
    2.7: ['#8a7a1f', '#ab9a2a', '#c9b83a', '#e0cf55'],
    mild: ['#2f6a2e', '#3c7c34', '#4e8f3c', '#62a246'],
  };
  const PINE = ['#1d4631', '#275539', '#326643', '#3f774f'];
  const OLIVE = ['#55664a', '#677a58', '#7b8e68', '#90a279'];
  const BARK = ['#3f2c20', '#4b3527', '#5a4030', '#6a4c39'];
  const BIRCH = ['#bdb8ac', '#d4cfc4', '#e8e4dc', '#2b2522'];
  const STEM = ['#466f2d', '#567f34', '#68923f'];
  const DEAD = ['#7a6a4a', '#8f7f5f', '#a39370'];
  const SUCC = ['#3f6f5e', '#4f7f6b', '#5f917a', '#72a48b'];
  const CACT = ['#335f3a', '#3f7a45', '#4f8f52', '#62a463'];

  const FLOWER_COL = {
    daisy: { petal: ['#f6f3e8', '#d8d3c3'], center: '#e5b12a' },
    buttercup: { petal: ['#f4d22f', '#d9b322'], center: '#c9951b' },
    poppy: { petal: ['#de3a30', '#b82b24'], center: '#2b1d1a' },
    clover: { petal: ['#e0a0c4', '#c27aa2'], center: '#b56592' },
    goldenrod: { petal: ['#efc63c', '#d2a42a'], center: '#efc63c' },
    lavender: { petal: ['#a88bd0', '#8669b4'], center: '#a88bd0' },
    bluebell: { petal: ['#7d8ae0', '#5c69c2'], center: '#5c69c2' },
    foxglove: { petal: ['#d27ab4', '#a85590'], center: '#f2d6e6' },
    coneflower: { petal: ['#c77bb8', '#a35c96'], center: '#6b3a1e' },
    hibiscus: { petal: ['#e8434f', '#c22d3a'], center: '#f5d24a' },
    bird: { petal: ['#f08a2a', '#3b5bd0'], center: '#2f6a2e' },
    desertmarigold: { petal: ['#f6d83a', '#e2bb22'], center: '#d89a16' },
  };

  class Plants {
    constructor(world) {
      this.world = world;
      this.list = [];
      this.flora = new Uint32Array(world.W * world.H);
      this.dirty = true;
      this.drawnSeason = -1;
      this.mildWinter = false;
      this.nextId = 1;
    }

    // ---- Generation ----------------------------------------------------
    generate(rng, biome) {
      const W = this.world.W;
      this.mildWinter = !biome.climate.snow;
      this.biome = biome;
      const occupied = new Uint8Array(W);
      const free = (x, r) => {
        for (let k = Math.max(0, x - r); k <= Math.min(W - 1, x + r); k++) if (occupied[k]) return false;
        return true;
      };
      const mark = (x, r) => { for (let k = Math.max(0, x - r); k <= Math.min(W - 1, x + r); k++) occupied[k] = 1; };

      const nTrees = rng.irange(biome.trees[0], biome.trees[1]);
      for (let n = 0; n < nTrees; n++) {
        for (let tries = 0; tries < 30; tries++) {
          const x = rng.irange(40, W - 40);
          if (!free(x, 30) || this.nearSurfaceRock(x, 8)) continue;
          this.add(rng, rng.pick(biome.treeKinds), x);
          mark(x, 26);
          break;
        }
      }
      const per100 = (k) => Math.round((biome.plants[k] || 0) * W / 100);
      for (let n = 0; n < per100('bush'); n++) {
        const x = rng.irange(10, W - 10);
        if (!free(x, 5)) continue;
        this.add(rng, 'bush', x); mark(x, 6);
      }
      for (let n = 0; n < per100('cactus'); n++) { const x = rng.irange(10, W - 10); if (free(x, 3)) { this.add(rng, 'cactus', x); mark(x, 3); } }
      for (let n = 0; n < per100('succulent'); n++) { const x = rng.irange(10, W - 10); if (free(x, 2)) { this.add(rng, 'succulent', x); mark(x, 2); } }
      for (let n = 0; n < per100('fern'); n++) { const x = rng.irange(5, W - 5); if (free(x, 1)) this.add(rng, 'fern', x); }
      for (let n = 0; n < per100('flower'); n++) this.add(rng, 'flower', rng.irange(3, W - 3), { flower: rng.pick(biome.flowers) });
      for (let n = 0; n < per100('tallgrass'); n++) this.add(rng, 'tallgrass', rng.irange(3, W - 3));
      for (let n = 0; n < per100('grass'); n++) this.add(rng, 'grass', rng.irange(2, W - 2));
      // draw order: big things at the back
      const order = { tree: 0, pine: 0, acacia: 0, olive: 0, palm: 0, bush: 1, cactus: 2, succulent: 2, fern: 2, tallgrass: 3, flower: 4, grass: 5 };
      this.list.sort((a, b) => (order[a.kind] ?? 3) - (order[b.kind] ?? 3));
      for (const p of this.list) this.growRoots(p);
      this.dirty = true;
    }

    nearSurfaceRock(x, r) {
      for (const sx of this.world.surfaceRocks || []) if (Math.abs(sx - x) < r + 10) return true;
      return false;
    }

    add(rng, kind, x, extra = {}) {
      const world = this.world;
      if (kind === 'apple' || kind === 'oak' || kind === 'birch' || kind === 'fig') { extra.tree = kind; kind = 'tree'; }
      if (kind === 'pine') kind = 'pine';
      const y = world.colTop(x);
      if (y >= world.H - 2 || y <= 4) return null;
      // don't plant on rock / water
      const g = world.mat[y * world.W + x];
      if (!P.soil[g] && g !== M.LOOSE) return null;
      const p = Object.assign({
        id: this.nextId++, kind, x, y, seed: rng.u32(), size: rng.range(0.7, 1.15),
        age: rng.range(0, 1), alive: true, foodAcc: rng.next(),
      }, extra);
      const big = { tree: 1, pine: 1, acacia: 1, olive: 1, palm: 1 };
      if (big[kind]) p.size = rng.range(0.8, 1.2);
      this.list.push(p);
      this.dirty = true;
      return p;
    }

    growRoots(p) {
      const world = this.world, W = world.W;
      const big = { tree: [4, 7, 30, 70], pine: [3, 5, 30, 60], acacia: [4, 6, 30, 70], olive: [3, 6, 25, 55], palm: [5, 8, 12, 25], bush: [2, 3, 10, 22], cactus: [1, 2, 6, 12] }[p.kind];
      if (!big) return;
      const rng = new AS.RNG([p.seed, 7, 11, 13]);
      const roots = rng.irange(big[0], big[1]);
      const walk = (x, y, ang, len, thick) => {
        for (let s = 0; s < len; s++) {
          ang += rng.range(-0.25, 0.25);
          ang = AS.clamp(ang, 0.25, Math.PI - 0.25);
          x += Math.cos(ang); y += Math.sin(ang) * 0.9;
          const ix = Math.round(x), iy = Math.round(y);
          if (!world.inb(ix, iy)) return;
          for (let t = 0; t < thick; t++) {
            const jx = ix + (t ? 1 : 0);
            if (!world.inb(jx, iy)) continue;
            const i = iy * W + jx;
            if (P.soil[world.mat[i]]) { world.mat[i] = M.ROOT; world.shade[i] = rng.int(256); }
            else if (world.mat[i] === M.ROCK || world.mat[i] === M.BEDROCK) return;
          }
          if (thick > 1 && s > len * 0.4) thick = 1;
          if (rng.chance(0.05) && len - s > 8) walk(x, y, ang + rng.range(-0.9, 0.9), (len - s) * 0.6, 1);
        }
      };
      for (let r = 0; r < roots; r++) {
        const a = Math.PI / 2 + rng.range(-1.1, 1.1);
        walk(p.x + rng.range(-1.5, 1.5), p.y + 1, a, rng.range(big[2], big[3]) * p.size, r < 2 ? 2 : 1);
      }
    }

    // ---- Seasonal food drops & life ------------------------------------
    // Called once per in-game "plant step" (every 30 ticks).
    update(sim, dtDays) {
      const world = this.world, season = sim.time.season, rng = sim.rand;
      const drought = sim.weather.droughtDays > 2 ? 0.4 : 1;
      const mast = sim.events.mastDays > 0 ? 2.2 : 1;
      for (const p of this.list) {
        if (!p.alive) continue;
        // buried plants die (e.g. under an ant mound)
        const bi = (p.y - 1) * world.W + p.x;
        if (P.solid[world.mat[bi]] && world.mat[bi] !== M.SNOW && world.mat[bi] !== M.LITTER) {
          if (rng.chance(0.02)) { p.alive = false; this.dirty = true; continue; }
        }
        const r = Plants.foodRate(p.kind, season, this.mildWinter) * drought * mast * (p.tree === 'birch' ? 0.3 : 1);
        if (r <= 0) continue;
        p.foodAcc += r * dtDays * (0.5 + p.size * 0.5);
        while (p.foodAcc >= 1) {
          p.foodAcc -= 1;
          this.dropFood(p, rng);
        }
        // autumn leaf fall
        if (season === 2 && p.kind === 'tree' && !this.mildWinter && rng.chance(0.25 * dtDays * 40)) this.drop(p, rng, M.LITTER, rng.int(4));
      }
      // occasional new sprouts in spring / early summer
      if ((season === 0 || season === 1) && rng.chance(0.6 * dtDays * 10)) {
        const kind = rng.chance(0.65) ? 'grass' : 'flower';
        const x = rng.irange(3, world.W - 4);
        const p = this.add(rng, kind, x, kind === 'flower' ? { flower: rng.pick(this.biome.flowers) } : {});
        if (p) { p.size *= 0.6; p.age = 0; }
      }
      // remove dead small plants, keep list tidy
      if (rng.chance(0.01)) this.list = this.list.filter((p) => p.alive);
    }

    static foodRate(kind, season, mild) {
      // food items per day per plant
      const t = {
        grass: [0.05, 0.25, 0.35, 0.02],
        tallgrass: [0.05, 0.5, 1.2, 0.05],
        flower: [0.05, 0.6, 0.7, 0.0],
        bush: [0.1, 1.6, 2.4, 0.1],
        tree: [0.2, 2.5, 5.0, 0.2],
        pine: [0.1, 0.4, 1.4, 0.8],
        acacia: [0.6, 2.0, 1.5, 0.4],
        olive: [0.1, 0.8, 3.5, 1.0],
        palm: [1.5, 2.2, 1.5, 1.2],
        succulent: [0.1, 0.4, 0.2, 0.05],
        cactus: [0.2, 0.9, 0.3, 0.05],
        fern: [0, 0.05, 0.05, 0],
      }[kind];
      if (!t) return 0;
      return mild && season === 3 ? t[0] : t[season];
    }

    dropFood(p, rng) {
      let ft = F.SEED;
      if (p.kind === 'tree') ft = p.tree === 'oak' || p.tree === 'birch' ? F.SEED : F.BERRY;
      else if (p.kind === 'bush' || p.kind === 'cactus' || p.kind === 'palm' || p.kind === 'olive') ft = F.BERRY;
      else if (p.kind === 'tallgrass') ft = F.GRAIN;
      const n = ft === F.BERRY && (p.kind === 'tree' || p.kind === 'palm') ? rng.irange(2, 5) : 1;
      for (let k = 0; k < n; k++) this.drop(p, rng, M.FOOD, ft);
    }

    drop(p, rng, m, s) {
      const world = this.world, W = world.W;
      const b = p.bounds || { x0: p.x - 2, x1: p.x + 2, y0: p.y - 8, y1: p.y - 1 };
      for (let tries = 0; tries < 6; tries++) {
        const x = rng.irange(b.x0, b.x1), y = rng.irange(b.y0, Math.max(b.y0, b.y1));
        if (!world.inb(x, y)) continue;
        const i = y * W + x;
        if (world.mat[i] === M.AIR && world.bg[i] === 0) { world.set(i, m, s); return true; }
      }
      return false;
    }

    // ---- Rendering into the flora layer ---------------------------------
    render(season) {
      const world = this.world;
      this.flora.fill(0);
      for (const p of this.list) {
        if (!p.alive) continue;
        const rng = new AS.RNG([p.seed, 1, 2, 3]);
        const d = new Draw(this.flora, world, p);
        switch (p.kind) {
          case 'grass': drawGrass(d, rng, p, season, this.mildWinter); break;
          case 'tallgrass': drawTallGrass(d, rng, p, season, this.mildWinter); break;
          case 'flower': drawFlower(d, rng, p, season, this.mildWinter); break;
          case 'bush': drawBush(d, rng, p, season, this.mildWinter); break;
          case 'tree': drawTree(d, rng, p, season, this.mildWinter); break;
          case 'pine': drawPine(d, rng, p, season, this.mildWinter); break;
          case 'acacia': drawAcacia(d, rng, p, season); break;
          case 'olive': drawOlive(d, rng, p, season); break;
          case 'palm': drawPalm(d, rng, p, season); break;
          case 'succulent': drawSucculent(d, rng, p, season); break;
          case 'cactus': drawCactus(d, rng, p, season); break;
          case 'fern': drawFern(d, rng, p, season, this.mildWinter); break;
        }
        p.bounds = d.bounds();
      }
      this.drawnSeason = season;
      this.dirty = false;
    }
  }
  AS.Plants = Plants;

  // ---- Drawing helpers ---------------------------------------------------
  class Draw {
    constructor(buf, world, p) {
      this.buf = buf; this.W = world.W; this.H = world.H; this.world = world;
      this.minX = 1e9; this.maxX = -1e9; this.minY = 1e9; this.maxY = -1e9;
      this.p = p;
    }
    px(x, y, hex) {
      x = Math.round(x); y = Math.round(y);
      if (x < 0 || y < 0 || x >= this.W || y >= this.H) return;
      const i = y * this.W + x;
      if (this.world.bg[i] === 1 && this.world.mat[i] !== M.AIR) return;
      this.buf[i] = C(hex);
      if (x < this.minX) this.minX = x; if (x > this.maxX) this.maxX = x;
      if (y < this.minY) this.minY = y; if (y > this.maxY) this.maxY = y;
    }
    line(x0, y0, x1, y1, hex, thick = 1) {
      const n = Math.max(Math.abs(x1 - x0), Math.abs(y1 - y0), 1);
      for (let s = 0; s <= n; s++) {
        const x = x0 + (x1 - x0) * s / n, y = y0 + (y1 - y0) * s / n;
        this.px(x, y, hex);
        if (thick > 1) this.px(x + 1, y, hex);
        if (thick > 2) this.px(x - 1, y, hex);
      }
    }
    // Shaded blob lit from the top-left. lightBias shifts the whole blob.
    blob(cx, cy, r, pal, rng, lightBias = 0, gcx = cx, gcy = cy, gr = r) {
      const r2 = r * r;
      for (let y = Math.floor(cy - r); y <= cy + r; y++) {
        for (let x = Math.floor(cx - r); x <= cx + r; x++) {
          const dx = x - cx, dy = y - cy;
          if (dx * dx + dy * dy > r2) continue;
          const nl = -0.45 * dx / r - 0.65 * dy / r;
          const gl = -0.35 * (x - gcx) / gr - 0.5 * (y - gcy) / gr;
          let l = 0.5 + nl * 0.45 + gl * 0.45 + lightBias + (rng.next() - 0.5) * 0.18;
          const k = l < 0.28 ? 0 : l < 0.5 ? 1 : l < 0.72 ? 2 : 3;
          this.px(x, y, pal[k]);
        }
      }
    }
    bounds() {
      return { x0: this.minX, x1: this.maxX, y0: this.minY, y1: this.maxY };
    }
  }

  function grassPal(season, mild) { return mild && season === 3 ? GRASS.mild : GRASS[season]; }

  function drawGrass(d, rng, p, season, mild) {
    const pal = grassPal(season, mild);
    const n = rng.irange(3, 7);
    for (let b = 0; b < n; b++) {
      const bx = p.x + rng.irange(-2, 2);
      const h = Math.max(3, Math.round(rng.range(4, 11) * p.size * (season === 3 && !mild ? 0.6 : 1)));
      const lean = rng.range(-1, 1);
      for (let t = 0; t < h; t++) {
        const f = t / h;
        d.px(bx + lean * f * f * h * 0.45, p.y - 1 - t, pal[f < 0.3 ? 0 : f < 0.6 ? 1 : f < 0.85 ? 2 : 3]);
      }
    }
  }

  function drawTallGrass(d, rng, p, season, mild) {
    const pal = season === 2 ? ['#a8873a', '#bd9b45', '#cfae52', '#dcbf63'] : grassPal(season, mild);
    const n = rng.irange(2, 4);
    for (let b = 0; b < n; b++) {
      const bx = p.x + rng.irange(-2, 2);
      const h = Math.round(rng.range(14, 30) * p.size * (season === 3 && !mild ? 0.7 : 1));
      const lean = rng.range(-1, 1);
      let tx = bx, ty = p.y - 1;
      for (let t = 0; t < h; t++) {
        const f = t / h;
        tx = bx + lean * f * f * h * 0.3; ty = p.y - 1 - t;
        d.px(tx, ty, pal[f < 0.25 ? 0 : f < 0.55 ? 1 : f < 0.8 ? 2 : 3]);
      }
      if (season === 1 || season === 2) {
        const head = season === 2 ? ['#c99a3a', '#e0b74e'] : ['#d6b04a', '#b88f33'];
        const hl = rng.irange(4, 7);
        for (let k = 0; k < hl; k++) {
          d.px(tx + (k % 2 ? 1 : 0), ty - k, head[k % 2]);
          if (k > 0 && k < hl - 1) d.px(tx - 1 + (k % 2 ? 1 : 0), ty - k, head[(k + 1) % 2]);
        }
      }
    }
  }

  function drawFlower(d, rng, p, season, mild) {
    const kind = p.flower || 'daisy';
    const col = FLOWER_COL[kind] || FLOWER_COL.daisy;
    const dead = season === 3 && !mild;
    const stemPal = dead ? DEAD : STEM;
    const low = kind === 'clover';
    const h = Math.round((low ? rng.range(4, 7) : kind === 'goldenrod' || kind === 'foxglove' || kind === 'lavender' ? rng.range(16, 30) : rng.range(10, 22)) * p.size);
    const sway = rng.range(-0.5, 0.5);
    let hx = p.x, hy = p.y - 1;
    for (let t = 0; t < h; t++) {
      hx = p.x + sway * t * t / h * 0.3; hy = p.y - 1 - t;
      d.px(hx, hy, stemPal[t < h * 0.5 ? 0 : 1]);
      if (!dead && (t === Math.round(h * 0.3) || t === Math.round(h * 0.55))) {
        const s = t === Math.round(h * 0.3) ? -1 : 1;
        d.px(hx + s, hy, stemPal[2]); d.px(hx + s * 2, hy - 1, stemPal[2]);
      }
    }
    if (dead) return;
    const blooming = season === 0 ? rng.chance(0.7) : season === 1 ? true : season === 3 ? false : rng.chance(0.25);
    if (!blooming) {
      if (season === 2 || (season === 3 && mild)) { d.px(hx, hy - 1, '#7d6136'); d.px(hx, hy - 2, '#8f7243'); }
      return;
    }
    const [pa, pb] = col.petal;
    if (kind === 'goldenrod' || kind === 'lavender' || kind === 'foxglove') {
      const top = Math.round(h * (kind === 'foxglove' ? 0.45 : 0.4));
      for (let t = 0; t < top; t++) {
        const yy = hy + t, xx = p.x + sway * (h - t) * (h - t) / h * 0.3;
        const spread = kind === 'goldenrod' ? Math.round(2 * (t / top)) + 1 : 1;
        for (let s = -spread; s <= spread; s++) if (rng.chance(kind === 'goldenrod' ? 0.55 : 0.7)) d.px(xx + s, yy, rng.chance(0.6) ? pa : pb);
      }
      return;
    }
    if (kind === 'clover') {
      d.px(hx, hy - 1, pa); d.px(hx - 1, hy - 1, pb); d.px(hx + 1, hy - 1, pb); d.px(hx, hy - 2, pa); d.px(hx, hy, pb);
      return;
    }
    const big = p.size > 0.95;
    d.px(hx, hy - 1, col.center);
    if (kind === 'poppy' || kind === 'hibiscus') {
      d.px(hx - 1, hy - 1, pa); d.px(hx + 1, hy - 1, pa); d.px(hx - 1, hy - 2, pa); d.px(hx + 1, hy - 2, pa);
      d.px(hx - 2, hy - 2, pb); d.px(hx + 2, hy - 2, pb); d.px(hx, hy, pb);
      if (big) { d.px(hx - 2, hy - 3, pa); d.px(hx + 2, hy - 3, pa); }
      return;
    }
    // daisy-like star
    const r = big ? 2 : 1;
    for (let k = 1; k <= r; k++) {
      d.px(hx - k, hy - 1, pa); d.px(hx + k, hy - 1, pa); d.px(hx, hy - 1 - k, pa); d.px(hx, hy - 1 + k, pb);
    }
    d.px(hx - 1, hy - 2, pb); d.px(hx + 1, hy - 2, pb); d.px(hx - 1, hy, pb); d.px(hx + 1, hy, pb);
    if (big) d.px(hx + 1, hy - 1, col.center);
  }

  function leafPal(season, mild, rng) {
    if (mild && season === 3) return LEAF.mild;
    if (season === 2) return rng.pick([LEAF[2], LEAF[2.5], LEAF[2.7]]);
    return LEAF[season] || LEAF[1];
  }

  function drawBush(d, rng, p, season, mild) {
    const r0 = rng.range(5, 9) * p.size;
    const n = rng.irange(4, 7);
    const bare = season === 3 && !mild;
    const cx0 = p.x, cy0 = p.y - r0 * 0.9;
    if (bare) {
      for (let b = 0; b < 6; b++) {
        const a = -Math.PI / 2 + rng.range(-1.1, 1.1), len = r0 * rng.range(0.8, 1.5);
        d.line(p.x, p.y - 1, p.x + Math.cos(a) * len, p.y - 1 + Math.sin(a) * len, BARK[2]);
      }
      return;
    }
    const pal = leafPal(season, mild, rng);
    const blobs = [];
    for (let b = 0; b < n; b++) {
      blobs.push([cx0 + rng.range(-r0, r0) * 0.9, cy0 - rng.range(-0.2, 0.6) * r0, rng.range(r0 * 0.5, r0 * 0.85)]);
    }
    blobs.sort((a, b) => b[1] - a[1]);
    for (const [bx, by, br] of blobs) d.blob(bx, Math.min(by, p.y - br * 0.6), br, pal, rng, 0, cx0, cy0, r0 * 1.3);
    // berries / blossoms
    if (season === 1 || season === 2) {
      const k = rng.irange(5, 12);
      for (let b = 0; b < k; b++) {
        const [bx, by, br] = rng.pick(blobs);
        const x = bx + rng.range(-br, br) * 0.7, y = Math.min(by, p.y - br * 0.6) + rng.range(-br, br) * 0.6;
        d.px(x, y, '#c42f3b'); d.px(x + 1, y, '#a3222e'); d.px(x, y - 1, '#e2646b');
      }
    } else if (season === 0) {
      const k = rng.irange(6, 14);
      for (let b = 0; b < k; b++) {
        const [bx, by, br] = rng.pick(blobs);
        d.px(bx + rng.range(-br, br) * 0.7, Math.min(by, p.y - br * 0.6) + rng.range(-br, br) * 0.6, rng.chance(0.5) ? '#f4e9ef' : '#e8a6c0');
      }
    }
  }

  function drawTrunk(d, rng, x, y0, y1, w, pal) {
    const h = y0 - y1;
    for (let t = 0; t <= h; t++) {
      const yy = y0 - t;
      const ww = Math.max(2, Math.round(w - (t / h) * (w * 0.4))) + (t < 2 ? 2 : 0);
      const xs = Math.round(x - ww / 2);
      for (let k = 0; k < ww; k++) {
        const c = k === 0 ? pal[0] : k === ww - 1 ? pal[1] : (rng.chance(0.15) ? pal[1] : pal[2 + (k === 1 ? 1 : 0)] || pal[2]);
        d.px(xs + k, yy, c);
      }
    }
  }

  function branchSkeleton(d, rng, x, y, ang, len, depth, col) {
    const x2 = x + Math.cos(ang) * len, y2 = y + Math.sin(ang) * len;
    d.line(x, y, x2, y2, col, depth > 2 ? 2 : 1);
    if (depth <= 0) return;
    const k = rng.irange(2, 3);
    for (let i = 0; i < k; i++) branchSkeleton(d, rng, x2, y2, ang + rng.range(-0.7, 0.7), len * rng.range(0.55, 0.75), depth - 1, col);
  }

  function drawTree(d, rng, p, season, mild) {
    const kind = p.tree || 'apple';
    const H = rng.range(58, 104) * p.size;
    const R = rng.range(17, 27) * p.size;
    const w = Math.round(rng.range(3, 5) * p.size + 0.5);
    const cx = p.x + rng.range(-3, 3), cy = p.y - H + R * 0.9;
    const bark = kind === 'birch' ? BIRCH : BARK;
    const bare = season === 3 && !mild;
    drawTrunk(d, rng, p.x, p.y - 1, Math.round(cy + R * 0.3), w, bark);
    if (kind === 'birch') {
      for (let t = 0; t < H * 0.7; t += rng.irange(3, 6)) d.px(p.x + rng.irange(-1, 1), p.y - 2 - t, '#2b2522');
    }
    // branches
    const nb = rng.irange(3, 5);
    for (let b = 0; b < nb; b++) {
      const by = p.y - 1 - (H - R) * rng.range(0.55, 0.95);
      const a = -Math.PI / 2 + rng.sign() * rng.range(0.4, 1.1);
      branchSkeleton(d, rng, p.x, by, a, R * rng.range(0.5, 0.8), bare ? 3 : 1, bark[1]);
    }
    if (bare) return;
    const pal = leafPal(season, mild, rng);
    const n = rng.irange(9, 15);
    const blobs = [];
    for (let b = 0; b < n; b++) {
      const a = rng.range(0, Math.PI * 2), rr = Math.sqrt(rng.next());
      blobs.push([cx + Math.cos(a) * rr * R * 1.05, cy + Math.sin(a) * rr * R * 0.7, rng.range(R * 0.33, R * 0.58)]);
    }
    blobs.sort((a, b) => b[1] - a[1]);
    for (const [bx, by, br] of blobs) {
      const bp = season === 2 && rng.chance(0.35) ? leafPal(2, mild, rng) : pal;
      d.blob(bx, by, br, bp, rng, 0, cx, cy, R);
    }
    // fruit / blossom
    if (kind !== 'birch') {
      const fruitCol = kind === 'fig' ? ['#5e2852', '#7d3a6e', '#9a5a8a'] : kind === 'oak' ? ['#5f4024', '#7a5530', '#93693e'] : ['#a8222e', '#c8323c', '#ea7072'];
      if (season === 1 || season === 2) {
        const k = rng.irange(7, 16);
        for (let f = 0; f < k; f++) {
          const [bx, by, br] = rng.pick(blobs);
          const x = Math.round(bx + rng.range(-br, br) * 0.75), y = Math.round(by + rng.range(-br, br) * 0.6);
          d.px(x, y, fruitCol[1]); d.px(x + 1, y, fruitCol[0]); d.px(x, y + 1, fruitCol[0]); d.px(x + 1, y + 1, fruitCol[0]);
          d.px(x, y, fruitCol[2]);
        }
      } else if (season === 0 && kind === 'apple') {
        const k = rng.irange(20, 40);
        for (let f = 0; f < k; f++) {
          const [bx, by, br] = rng.pick(blobs);
          d.px(bx + rng.range(-br, br) * 0.8, by + rng.range(-br, br) * 0.7, rng.chance(0.5) ? '#fbeef2' : '#f2bfd0');
        }
      }
    }
  }

  function drawPine(d, rng, p, season, mild) {
    const H = rng.range(62, 110) * p.size;
    const maxW = rng.range(11, 17) * p.size;
    drawTrunk(d, rng, p.x, p.y - 1, p.y - H * 0.3, 3, BARK);
    const crownTop = p.y - H, crownBot = p.y - H * 0.22;
    const tiers = rng.irange(5, 8);
    const th = (crownBot - crownTop) / tiers;
    const snow = season === 3 && !mild;
    for (let t = 0; t < tiers; t++) {
      const ty0 = crownTop + t * th * 0.92, ty1 = ty0 + th * 1.35;
      const wmax = maxW * (0.3 + 0.7 * (t + 1) / tiers);
      for (let y = Math.floor(ty0); y <= ty1; y++) {
        const f = (y - ty0) / (ty1 - ty0);
        const hw = Math.max(1, wmax * f + rng.range(-0.8, 0.8));
        for (let x = Math.round(p.x - hw); x <= p.x + hw; x++) {
          const side = (x - p.x) / (hw + 0.01);
          let l = 0.55 - side * 0.3 - f * 0.25 + rng.range(-0.15, 0.15);
          let c = PINE[l < 0.3 ? 0 : l < 0.5 ? 1 : l < 0.68 ? 2 : 3];
          if (snow && f < 0.25 && rng.chance(0.75)) c = rng.chance(0.5) ? '#eef3f7' : '#dfe8ef';
          d.px(x, y, c);
        }
      }
    }
    // cones
    if (season === 2 || season === 3) {
      for (let k = 0; k < 6; k++) d.px(p.x + rng.range(-maxW, maxW) * 0.6, rng.range(crownTop + 10, crownBot), '#6b4a2a');
    }
  }

  function drawAcacia(d, rng, p, season) {
    const H = rng.range(45, 70) * p.size;
    const top = p.y - H;
    drawTrunk(d, rng, p.x, p.y - 1, top + H * 0.45, 3, BARK);
    const forks = rng.irange(2, 3);
    const tips = [];
    for (let f = 0; f < forks; f++) {
      const tx = p.x + (f - (forks - 1) / 2) * rng.range(10, 18) * p.size;
      d.line(p.x, top + H * 0.45, tx, top + 6, BARK[2], 2);
      tips.push(tx);
    }
    const rx = rng.range(26, 38) * p.size, ry = rng.range(6, 9);
    const cx = p.x, cy = top + 3;
    const pal = season === 3 ? OLIVE : ['#4f6b2a', '#5f7d33', '#73913e', '#88a64b'];
    for (let y = Math.floor(cy - ry); y <= cy + ry * 0.6; y++) {
      for (let x = Math.floor(cx - rx); x <= cx + rx; x++) {
        const dx = (x - cx) / rx, dy = (y - cy) / ry;
        if (dx * dx + dy * dy > 1 + rng.range(-0.15, 0.1)) continue;
        const l = 0.55 - dy * 0.35 - dx * 0.1 + rng.range(-0.2, 0.2);
        d.px(x, y, pal[l < 0.3 ? 0 : l < 0.5 ? 1 : l < 0.7 ? 2 : 3]);
      }
    }
    if (season === 0) for (let k = 0; k < 20; k++) d.px(cx + rng.range(-rx, rx) * 0.9, cy + rng.range(-ry, ry * 0.4), '#f1d34a');
  }

  function drawOlive(d, rng, p, season) {
    const H = rng.range(38, 58) * p.size, R = rng.range(15, 22) * p.size;
    const cx = p.x + rng.range(-4, 4), cy = p.y - H + R * 0.8;
    // gnarled trunk
    let x = p.x;
    for (let t = 0; t < H - R * 0.6; t++) {
      x += rng.range(-0.6, 0.6);
      for (let k = -2; k <= 2; k++) d.px(x + k, p.y - 1 - t, BARK[k === -2 ? 0 : k === 2 ? 1 : 2 + (rng.chance(0.3) ? 1 : 0)] || BARK[2]);
    }
    const blobs = [];
    for (let b = 0; b < rng.irange(8, 12); b++) {
      const a = rng.range(0, Math.PI * 2), rr = Math.sqrt(rng.next());
      blobs.push([cx + Math.cos(a) * rr * R * 1.1, cy + Math.sin(a) * rr * R * 0.6, rng.range(R * 0.3, R * 0.5)]);
    }
    blobs.sort((a, b) => b[1] - a[1]);
    for (const [bx, by, br] of blobs) d.blob(bx, by, br, OLIVE, rng, 0, cx, cy, R);
    if (season === 2 || season === 3) {
      for (let k = 0; k < 14; k++) {
        const [bx, by, br] = rng.pick(blobs);
        d.px(bx + rng.range(-br, br) * 0.7, by + rng.range(-br, br) * 0.5, '#2a2333');
      }
    }
  }

  function drawPalm(d, rng, p, season) {
    const H = rng.range(60, 95) * p.size;
    const lean = rng.range(-0.25, 0.25);
    let tx = p.x, ty = p.y - 1;
    for (let t = 0; t < H; t++) {
      tx = p.x + lean * t * t / H * 0.5; ty = p.y - 1 - t;
      const ring = (t % 4) === 0;
      d.px(tx - 1, ty, ring ? '#5a4632' : '#6e573e'); d.px(tx, ty, ring ? '#6e573e' : '#87704f'); d.px(tx + 1, ty, '#5a4632');
    }
    const fronds = rng.irange(7, 10);
    for (let f = 0; f < fronds; f++) {
      const a = -Math.PI / 2 + (f / (fronds - 1) - 0.5) * Math.PI * 1.5 + rng.range(-0.15, 0.15);
      const len = rng.range(18, 30) * p.size;
      let x = tx, y = ty, ang = a;
      for (let s = 0; s < len; s++) {
        ang += 0.035 * Math.sign(Math.cos(a));
        x += Math.cos(ang); y += Math.sin(ang) + s / len * 0.6;
        d.px(x, y, s < len * 0.5 ? '#2f6a2e' : '#3e7f34');
        if (s % 2 === 0 && s > 2) { d.px(x, y + 1, '#4f903c'); d.px(x, y + 2, '#62a246'); }
      }
    }
    for (let k = 0; k < rng.irange(2, 5); k++) { d.px(tx + rng.irange(-2, 2), ty + 2 + rng.irange(0, 1), '#6b4a22'); }
  }

  function drawSucculent(d, rng, p, season) {
    const n = rng.irange(7, 11);
    const L = rng.range(6, 13) * p.size;
    for (let k = 0; k < n; k++) {
      const a = -Math.PI / 2 + (k / (n - 1) - 0.5) * Math.PI * 0.95 + rng.range(-0.1, 0.1);
      const len = L * rng.range(0.7, 1.1) * (1 - Math.abs(Math.cos(a)) * 0.35);
      for (let s = 0; s < len; s++) {
        const x = p.x + Math.cos(a) * s, y = p.y - 1 + Math.sin(a) * s;
        d.px(x, y, SUCC[s < len * 0.3 ? 1 : s < len * 0.8 ? 2 : 0]);
        if (s < len * 0.5) d.px(x + 1, y, SUCC[3]);
      }
    }
    if (season === 1 && p.size > 1.0) {
      const h = L * 2.2;
      for (let t = 0; t < h; t++) d.px(p.x, p.y - 2 - t, t > h * 0.7 ? '#e9c84a' : '#6d7a3a');
    }
  }

  function drawCactus(d, rng, p, season) {
    const h = Math.round(rng.range(12, 30) * p.size), w = 2;
    for (let t = 0; t < h; t++) {
      for (let k = -w; k <= w; k++) {
        const c = k === -w ? CACT[3] : k === w ? CACT[0] : (k === 0 ? CACT[2] : CACT[1]);
        d.px(p.x + k, p.y - 1 - t, (t === h - 1 && Math.abs(k) === w) ? CACT[1] : c);
      }
    }
    const arms = rng.irange(0, 2);
    for (let a = 0; a < arms; a++) {
      const s = a === 0 ? -1 : 1, ay = p.y - 1 - Math.round(h * rng.range(0.35, 0.6)), al = rng.irange(3, 5), ah = rng.irange(4, 8);
      for (let k = 1; k <= al; k++) { d.px(p.x + s * (w + k), ay, CACT[1]); d.px(p.x + s * (w + k), ay - 1, CACT[2]); }
      for (let t = 0; t < ah; t++) { d.px(p.x + s * (w + al), ay - t, CACT[2]); d.px(p.x + s * (w + al + 1), ay - t, CACT[0]); }
    }
    for (let k = 0; k < h / 2; k++) d.px(p.x + rng.irange(-w - 1, w + 1), p.y - 1 - rng.irange(0, h), '#d8d3b0');
    if (season === 1) { d.px(p.x, p.y - 1 - h, '#e0434f'); d.px(p.x - 1, p.y - h, '#e0434f'); d.px(p.x + 1, p.y - h, '#f2c94a'); }
  }

  function drawFern(d, rng, p, season, mild) {
    const pal = season === 3 && !mild ? DEAD : season === 2 && !mild ? ['#7a6a2a', '#91803a', '#a8964a'] : ['#2f6a2e', '#3e7f34', '#56963f'];
    const n = rng.irange(4, 7);
    for (let f = 0; f < n; f++) {
      const dir = f % 2 ? 1 : -1;
      const len = rng.range(8, 16) * p.size;
      let x = p.x, y = p.y - 1, ang = -Math.PI / 2 + dir * rng.range(0.1, 0.7);
      for (let s = 0; s < len; s++) {
        ang += dir * 0.09;
        x += Math.cos(ang); y += Math.sin(ang);
        d.px(x, y, pal[0]);
        if (s > 1 && s % 2 === 0) { d.px(x - Math.sin(ang), y + Math.cos(ang), pal[1]); d.px(x + Math.sin(ang), y - Math.cos(ang), pal[2]); }
      }
    }
  }
})(window.AS);
