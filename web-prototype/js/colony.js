'use strict';
// Colony: queen, brood life cycle, food economy, task allocation, upgrades, nuptial flights.
(function (AS) {
  const M = AS.M, P = AS.MP, F = AS.F, FL = AS.FLAG;

  AS.UPGRADES = [
    { id: 'walls', name: 'Packed Walls', cost: 40, pop: 15, desc: 'Workers cement tunnel walls with saliva and clay. Cave-ins happen 65% less often.' },
    { id: 'trails', name: 'Strong Trails', cost: 50, pop: 30, desc: 'Pheromone trails last twice as long and foragers move 15% faster.' },
    { id: 'fertility', name: 'Royal Jelly', cost: 70, pop: 30, desc: 'A pampered queen lays 50% more eggs.' },
    { id: 'weatherSense', name: 'Weather Sense', cost: 80, pop: 40, desc: 'Earlier storm warnings. Foragers rush home and workers plug the entrances before a storm hits.' },
    { id: 'thermo', name: 'Brood Thermoregulation', cost: 90, pop: 60, desc: 'Nurses keep brood at the ideal temperature: brood grows 30% faster and survives cold snaps.' },
    { id: 'rafting', name: 'Flood Instinct', cost: 100, pop: 60, desc: 'Ants survive 3x longer underwater and nurses evacuate brood from flooding chambers.' },
    { id: 'soldiers', name: 'Soldier Caste', cost: 120, pop: 80, desc: 'Raise big-headed soldiers that hunt down intruders. Set the soldier share in Colony.' },
    { id: 'granary', name: 'Dry Granary', cost: 110, pop: 90, desc: 'Food chambers are lined with dry soil: stored food spoils far less and is worth 25% more.' },
    { id: 'deep', name: 'Deep Excavation', cost: 140, pop: 120, desc: 'The colony plans a deeper, wider nest with up to 6 entrances.' },
    { id: 'aphids', name: 'Aphid Herding', cost: 160, pop: 150, desc: 'Workers tend aphids on nearby plants for a steady trickle of honeydew.' },
    { id: 'nuptial', name: 'Royal Brood', cost: 220, pop: 250, desc: 'The colony may raise winged princesses and males for a summer nuptial flight.' },
  ];
  AS.UPGRADE_BY_ID = Object.fromEntries(AS.UPGRADES.map((u) => [u.id, u]));

  const STAGE = AS.BROOD_STAGE = { EGG: 0, LARVA: 1, PUPA: 2 };
  AS.STAGE_NAMES = ['Egg', 'Larva', 'Pupa'];
  const DUR = [1.0, 1.6, 1.4];
  const MEALS = { worker: 2, soldier: 3, male: 3, princess: 5 };

  class Colony {
    constructor(sim, opts = {}) {
      this.sim = sim;
      this.world = sim.world;
      this.nest = sim.nest;
      this.species = sim.species;
      this.ants = [];
      this.brood = [];
      this.broodAt = new Map();
      this.queen = null;
      this.nextId = 1;
      this.upgrades = new Set();
      this.priority = { forage: 1, dig: 1, nurse: 1 };
      this.soldierRatio = 0.12;
      this.foodUnits = 0;
      this.foodCells = [];
      this.foodDebt = 0;
      this.trashWork = [];
      this.trashCount = 0;
      this.pickupWork = [];
      this.hungryLarvae = 0;
      this.foodSpots = [];
      this.eggAcc = 0;
      this.honeyAcc = 0;
      this.stats = { born: 0, died: 0, causes: {}, foodIn: 0, peak: 0, alatesFlown: 0, flights: 0 };
      this.history = [];
      this.dead = false;
      this.starving = 0;
      this.flightYear = -1;
      this.flightActive = false;
      this.canForage = true;
      this.taskCounts = {};
      this.lastDay = -1;
      this.plugTimer = 0;
      this.sprites = AS.buildAntSprites(this.species);
      this.spawnInitial(opts.start || 'young');
    }

    has(id) { return this.upgrades.has(id); }

    // Nurses shuffle brood up toward warm soil by day and down at night, and a big brood pile
    // makes its own heat: so brood sits warmer than the bare soil temperature at its depth.
    broodTemp(depth) {
      const w = this.sim.weather;
      const soil = w.tempAt(depth);
      const surfaceDay = w.seasonalTemp(this.sim.time.dayFloat) + w.climate.diurnal * 0.6;
      const pileHeat = Math.min(4, 1 + this.brood.length * 0.02);
      return Math.max(soil, AS.lerp(soil, surfaceDay, 0.5)) + pileHeat;
    }
    get population() { let n = 0; for (const a of this.ants) if (a.alive) n++; return n; }
    get workers() { let n = 0; for (const a of this.ants) if (a.alive && (a.caste === 'worker' || a.caste === 'soldier')) n++; return n; }

    // ---- Setup ----------------------------------------------------------------
    spawnInitial(mode) {
      const sim = this.sim, nest = this.nest, w = this.world, rng = sim.rand;
      const qc = nest.ofType('queen')[0];
      if (mode === 'founding') {
        // only the entrance shaft top is open; the queen has to dig her own chamber
        const e = nest.entrances[0];
        nest.excavateAll((i) => !nest.chamberMap[i] && ((i / w.W) | 0) < w.surf[e.x] + 6);
        const q = this.addAnt('queen', e.x, w.surf[e.x] - 1);
        this.queen = q;
        q.reserve = 40;
      } else {
        nest.excavateAll((i) => !nest.chamberMap[i] || nest.chamberMap[i] === qc.id);
        const [qx, qy] = this.floorSpot(qc, rng);
        this.queen = this.addAnt('queen', qx, qy);
        const n = rng.irange(14, 22);
        for (let k = 0; k < n; k++) {
          const [x, y] = this.floorSpot(qc, rng);
          const a = this.addAnt('worker', x, y);
          a.age = rng.range(0, 12);
          a.callow = 0;
        }
        // brood at every stage, some pupae close to hatching
        const nb = rng.irange(10, 16);
        for (let k = 0; k < nb; k++) {
          const stage = k < nb * 0.4 ? STAGE.EGG : k < nb * 0.75 ? STAGE.LARVA : STAGE.PUPA;
          const b = this.newBrood(stage, 'worker');
          b.age = rng.range(0, DUR[stage] * 0.9);
          if (stage === STAGE.LARVA) b.meals = rng.int(2);
          this.placeBrood(b, qc.cx, qc.floorY, qc);
        }
        // a small seed store to get going
        const seeds = rng.irange(45, 70);
        for (let k = 0; k < seeds; k++) {
          const [x, y] = this.floorSpot(qc, rng);
          const i = y * w.W + x;
          if (w.mat[i] === M.AIR) w.set(i, M.FOOD, AS.FOOD.SEED);
        }
      }
      this.refreshStores();
    }

    floorSpot(c, rng) {
      const w = this.world, W = w.W;
      const floor = [];
      for (const i of c.cells) if (w.mat[i] === M.AIR && P.solid[w.mat[i + W]]) floor.push(i);
      const i = floor.length ? rng.pick(floor) : (c.cy * W + c.cx);
      return [i % W, (i / W) | 0];
    }

    addAnt(caste, x, y) {
      const a = new AS.Ant(this.nextId++, caste, x, y, this);
      this.ants.push(a);
      return a;
    }

    newBrood(stage, caste) {
      return { id: this.nextId++, stage, caste, x: 0, y: 0, age: 0, meals: 0, wet: 0, alive: true, carried: false, misplaced: false };
    }

    // ---- Brood placement ----------------------------------------------------------
    placeBrood(b, nx, ny, chamber) {
      const w = this.world, W = w.W;
      let bestI = -1, bestD = 1e9;
      // first try a dry spot in the given chamber, then any dry spot nearby
      for (const cid of chamber ? [chamber.id, 0] : [0]) {
        for (let dy = -7; dy <= 7; dy++) {
          for (let dx = -10; dx <= 10; dx++) {
            const x = nx + dx, y = ny + dy;
            if (!w.inb(x, y)) continue;
            const i = y * W + x;
            if (w.mat[i] !== M.AIR || this.broodAt.has(i) || AS.wetNear(w, i)) continue;
            if (cid && this.nest.chamberMap[i] !== cid) continue;
            const below = i + W;
            if (!(P.solid[w.mat[below]] || this.broodAt.has(below))) continue;
            const d = dx * dx + dy * dy * 2 + (dy < 0 ? 4 : 0);
            if (d < bestD) { bestD = d; bestI = i; }
          }
        }
        if (bestI >= 0) break;
      }
      if (bestI < 0) bestI = AS.clamp(ny, 0, w.H - 1) * W + AS.clamp(nx, 0, W - 1);
      if (this.broodAt.get(b.cell) === b) this.broodAt.delete(b.cell);
      b.cell = bestI; b.x = bestI % W; b.y = (bestI / W) | 0;
      b.carried = false;
      this.broodAt.set(bestI, b);
      if (!this.brood.includes(b)) this.brood.push(b);
    }

    pickBrood(b, ant) {
      if (this.broodAt.get(b.cell) === b) this.broodAt.delete(b.cell);
      b.carried = true;
      ant.carry = AS.CARRY.BROOD;
      ant.carryRef = b;
    }

    killBrood(b, cause) {
      if (!b.alive) return;
      b.alive = false;
      if (this.broodAt.get(b.cell) === b) this.broodAt.delete(b.cell);
      const w = this.world;
      if (!b.carried && w.mat[b.cell] === M.AIR) w.set(b.cell, M.WASTE, 0);
      this.stats.causes['brood: ' + cause] = (this.stats.causes['brood: ' + cause] || 0) + 1;
    }

    // ---- Death -----------------------------------------------------------------------
    kill(a, cause) {
      if (!a.alive) return;
      a.alive = false;
      this.stats.died++;
      this.stats.causes[cause] = (this.stats.causes[cause] || 0) + 1;
      if (this.sim.storyKeeper) this.sim.storyKeeper.death(a, cause);
      const w = this.world, W = w.W;
      if (a.carry === AS.CARRY.BROOD && a.carryRef) { const b = a.carryRef; b.carried = false; this.placeBrood(b, a.x, a.y, null); }
      // leave a body behind
      const i = a.y * W + a.x;
      if (cause !== 'flew away' && cause !== 'eaten' && w.inb(a.x, a.y)) {
        if (w.mat[i] === M.AIR) w.set(i, M.CORPSE, 0);
        else if (a.y > 0 && w.mat[i - W] === M.AIR) w.set(i - W, M.CORPSE, 0);
      }
      if (a === this.queen) {
        this.queen = null;
        AS.bus.emit('banner', { text: 'THE QUEEN HAS DIED', sub: `Cause: ${cause}. Without her, no new eggs will be laid.`, kind: 'bad' });
        AS.story.event(this.sim, `The queen has died (${cause}). No new eggs will be laid.`, { kind: 'bad', icon: '♛', x: a.x, y: a.y, major: true });
      }
      if (this.sim.selected === a) AS.bus.emit('selected-died', a);
    }

    lightningAt(x, y) {
      for (const a of this.ants) {
        if (a.alive && this.world.bg[a.y * this.world.W + a.x] === 0 && Math.abs(a.x - x) < 6 && Math.abs(a.y - y) < 8) this.kill(a, 'lightning');
      }
    }

    // ---- Per tick ---------------------------------------------------------------------
    update() {
      const sim = this.sim, t = sim.time.tick;
      const ants = this.ants;
      for (let k = 0; k < ants.length; k++) {
        const a = ants[k];
        if (a.alive) AS.antUpdate(a, this, sim);
      }
      if (t % 30 === 0) this.slowUpdate(30 / AS.DAY_TICKS);
      if (t % 90 === 45) this.allocate();
      if (t % 600 === 300) {
        this.ants = this.ants.filter((a) => a.alive);
        this.brood = this.brood.filter((b) => b.alive);
      }
      const day = sim.time.day;
      if (day !== this.lastDay) { this.lastDay = day; this.dailyRecord(); }
    }

    refreshStores() {
      const w = this.world, mat = w.mat, sub = w.sub;
      const cells = [];
      let units = 0;
      const mult = (this.has('granary') ? 1.25 : 1);
      for (const c of this.nest.chambers) {
        if (c.type === 'midden') continue;
        for (const i of c.cells) {
          if (mat[i] === M.FOOD) {
            cells.push(i);
            let v = AS.FOOD_VALUE[sub[i]] || 2;
            if (sub[i] === AS.FOOD.SEED || sub[i] === AS.FOOD.GRAIN) v *= this.species.seedBonus;
            units += v * mult;
          }
        }
      }
      this.foodCells = cells;
      this.foodUnits = Math.round(units);
    }

    consumeGrain() {
      const w = this.world;
      const rng = this.sim.rand;
      for (let tries = 0; tries < 6 && this.foodCells.length; tries++) {
        const k = rng.int(this.foodCells.length);
        const i = this.foodCells[k];
        this.foodCells[k] = this.foodCells[this.foodCells.length - 1];
        this.foodCells.pop();
        if (w.mat[i] !== M.FOOD) continue;
        let v = AS.FOOD_VALUE[w.sub[i]] || 2;
        if (w.sub[i] === AS.FOOD.SEED || w.sub[i] === AS.FOOD.GRAIN) v *= this.species.seedBonus;
        v *= this.has('granary') ? 1.25 : 1;
        w.set(i, M.AIR, 0);
        return v;
      }
      return 0;
    }

    // spend food units on upgrades
    spend(units) {
      let got = 0;
      this.refreshStores();
      while (got < units) {
        const v = this.consumeGrain();
        if (!v) break;
        got += v;
      }
      this.refreshStores();
      return got >= units;
    }

    buy(id) {
      const u = AS.UPGRADE_BY_ID[id];
      if (!u || this.has(id)) return false;
      if (this.population < u.pop || this.foodUnits < u.cost) return false;
      if (!this.spend(u.cost)) return false;
      this.upgrades.add(id);
      if (id === 'walls') {
        this.sim.physics.collapseMul = 0.35;
      }
      const q = this.queen;
      AS.story.event(this.sim, `Upgrade unlocked: ${u.name}.`, { kind: 'good', icon: '⬆', x: q ? q.x : undefined, y: q ? q.y : undefined });
      return true;
    }

    slowUpdate(dt) {
      const sim = this.sim, w = this.world, rng = sim.rand, weather = sim.weather;
      const season = sim.time.season;
      this.refreshStores();

      // --- food consumption ---
      const coldFactor = weather.temp < 8 ? 0.35 : 1;
      let need = 0;
      for (const a of this.ants) {
        if (!a.alive) continue;
        need += a.caste === 'queen' ? 1.6 : a.caste === 'soldier' ? 0.38 : a.caste === 'worker' ? 0.24 : 0.4;
      }
      this.foodDebt += need * dt * coldFactor;
      let guard = 0;
      while (this.foodDebt >= 1 && guard++ < 50) {
        const v = this.consumeGrain();
        if (!v) break;
        this.foodDebt -= v;
      }
      if (this.foodDebt > 3) {
        this.starving += dt;
        this.foodDebt = 3;
      } else this.starving = Math.max(0, this.starving - dt * 2);
      if (this.starving > 0.6) {
        for (const a of this.ants) {
          if (!a.alive) continue;
          const p = (a.caste === 'queen' ? 0.05 : 0.5) * dt * Math.min(3, this.starving);
          if (rng.chance(p)) this.kill(a, 'starvation');
        }
      }

      // --- queen lays eggs ---
      const q = this.queen;
      if (q && q.alive && !(this.workers === 0 && this.brood.length >= 12)) {
        const pop = this.workers;
        const t = this.broodTemp(this.nest.depthAt(q.x, q.y));
        const tf = AS.clamp((t - 4) / 14, 0.1, 1.15);
        const sf = [1, 1.2, 0.55, sim.biome.climate.snow ? 0.05 : 0.5][season];
        const ff = this.workers === 0 ? 1 : AS.clamp(this.foodUnits / (pop * 0.6 + 12), 0.08, 1.2);
        const cap = pop * 1.1 + 18;
        const room = this.brood.length < cap ? 1 : 0.1;
        const rate = this.species.eggRate * (10 + Math.min(pop, 900) * 0.11) * tf * sf * ff * room * (this.has('fertility') ? 1.5 : 1) * (this.starving > 0 ? 0.2 : 1);
        this.eggAcc += rate * dt;
        while (this.eggAcc >= 1) {
          this.eggAcc -= 1;
          const b = this.newBrood(STAGE.EGG, this.chooseCaste());
          if (this.sim.storyKeeper) this.sim.storyKeeper.eggs++;
          const qc = this.nest.chamberAt(q.x, q.y);
          this.placeBrood(b, q.x, q.y, qc);
        }
      }

      // --- brood development ---
      const thermo = this.has('thermo') ? 1.3 : 1;
      const noWorkers = this.workers === 0;
      let hungry = 0;
      for (const b of this.brood) {
        if (!b.alive) continue;
        const mi = b.cell;
        if (!b.carried && w.mat[mi] === M.WATER) {
          b.wet += dt;
          if (b.wet > (this.has('rafting') ? 0.4 : 0.18)) { this.killBrood(b, 'drowned'); continue; }
        } else b.wet = Math.max(0, b.wet - dt);
        if (!b.carried && P.solid[w.mat[mi]] && w.mat[mi] !== M.FOOD) {
          // buried by a cave-in
          if (rng.chance(dt * 8)) { this.killBrood(b, 'crushed'); continue; }
        }
        let T = this.broodTemp(this.nest.depthAt(b.x, b.y));
        if (this.has('thermo')) T = AS.lerp(T, 27, 0.5);
        const rate = AS.clamp((T - 2) / 18, 0.25, 1.3) * (T > 38 ? 0.4 : 1) * thermo;
        b.age += dt * rate;
        if (T < -2 && !this.has('thermo') && rng.chance(dt * 0.6)) { this.killBrood(b, 'froze'); continue; }
        if (b.stage === STAGE.EGG) {
          if (b.age >= DUR[0]) { b.stage = STAGE.LARVA; b.age = 0; }
        } else if (b.stage === STAGE.LARVA) {
          const needM = MEALS[b.caste] || 2;
          if (noWorkers && b.age > DUR[1] * 0.5) b.meals = needM;   // founding queen feeds from her reserves
          b.hungry = b.meals < Math.ceil(needM * Math.min(1, (b.age + 0.4) / DUR[1]));
          if (b.hungry) hungry++;
          if (b.age >= DUR[1] && b.meals >= needM) { b.stage = STAGE.PUPA; b.age = 0; b.hungry = false; }
          else if (b.age > DUR[1] * 2.6) { this.killBrood(b, 'starved'); continue; }
        } else if (b.stage === STAGE.PUPA) {
          if (b.age >= DUR[2]) this.eclose(b);
        }
      }
      this.hungryLarvae = hungry;

      // --- misplaced brood (eggs by the queen, flooded, or stranded) ---
      const broodCh = this.nest.ofType('brood').filter((c) => c.cells.some((i) => AS.navWalkable(w, i)));
      const pick = new Set();
      for (const b of this.brood) {
        if (!b.alive || b.carried) continue;
        const ch = this.nest.chamberMap[b.cell];
        const ct = ch ? this.nest.byId(ch) : null;
        const wet = w.mat[b.cell + 1] === M.WATER || w.mat[b.cell - 1] === M.WATER || w.mat[b.cell - w.W] === M.WATER || w.mat[b.cell] === M.WATER;
        b.misplaced = (broodCh.length > 0 && (!ct || ct.type !== 'brood')) || wet;
        if (b.misplaced) {
          for (let k = 0; k < 8; k++) {
            const j = b.cell + AS.NAV_DY[k] * w.W + AS.NAV_DX[k];
            if (AS.navWalkable(w, j)) pick.add(j);
          }
          if (AS.navWalkable(w, b.cell)) pick.add(b.cell);
        }
      }
      this.pickupWork = Array.from(pick);

      // --- foraging conditions ---
      const daylight = sim.time.daylight;
      const cold = weather.temp < (4 + (1 - this.species.coldTol) * 8);
      const hot = weather.temp > 40 + this.species.droughtTol * 6;
      this.canForage = daylight > 0.2 && weather.rain < 0.12 && !cold && !hot && !this.nest.plugged && !this.dead;

      // --- recruitment spots decay ---
      for (const s of this.foodSpots) s.s *= Math.pow(0.5, dt * 6);
      this.foodSpots = this.foodSpots.filter((s) => s.s > 0.05);

      // --- aphid honeydew ---
      if (this.has('aphids') && season !== 3) {
        const e = this.nest.entrances;
        for (const p of sim.plants.list) {
          if (!p.alive || !(p.kind === 'bush' || p.kind === 'tree' || p.kind === 'tallgrass')) continue;
          if (!e.some((en) => Math.abs(en.x - p.x) < 220)) continue;
          this.honeyAcc += dt * (p.kind === 'tree' ? 2 : 0.8);
        }
        const plants = sim.plants.list.filter((p) => p.alive && (p.kind === 'bush' || p.kind === 'tree') && e.some((en) => Math.abs(en.x - p.x) < 220));
        while (this.honeyAcc >= 1 && plants.length) {
          this.honeyAcc -= 1;
          sim.plants.drop(rng.pick(plants), rng, M.FOOD, AS.FOOD.HONEY);
        }
        if (!plants.length) this.honeyAcc = 0;
      }

      // --- weather sense: plug entrances before storms ---
      const severe = weather.state === 'storm' || weather.state === 'deluge';
      if (this.has('weatherSense')) {
        const warned = weather.warned && (weather.next === 'storm' || weather.next === 'deluge');
        if ((warned || severe) && !this.nest.plugged) {
          this.plugTimer += dt;
          if (this.plugTimer > 0.03) {
            this.nest.plugEntrances();
            const e = this.nest.entrances[0];
            AS.story.event(this.sim, 'Workers plug the entrances against the storm.', { icon: '🚧', x: e && e.x, y: e && e.y });
          }
        } else if (!warned && !severe && this.nest.plugged && weather.rain < 0.08) {
          this.plugTimer -= dt;
          if (this.plugTimer < -0.12) {
            this.nest.unplugEntrances(); this.plugTimer = 0;
            const e = this.nest.entrances[0];
            AS.story.event(this.sim, 'The storm has passed: entrances are being reopened.', { icon: '🚪', x: e && e.x, y: e && e.y });
          }
        }
      }

      this.scanTrash();
      this.checkFlight();

      const pop = this.population;
      if (pop > this.stats.peak) this.stats.peak = pop;
      if (!this.dead && pop === 0 && this.brood.length === 0) {
        this.dead = true;
        AS.bus.emit('banner', { text: 'THE COLONY HAS PERISHED', sub: 'Start a new world from the menu (Panel → Game).', kind: 'bad' });
        AS.story.event(this.sim, `The colony has perished after ${this.sim.dayNumber} days.`, { kind: 'bad', icon: '✝', major: true });
      }
    }

    chooseCaste() {
      const sim = this.sim, rng = sim.rand, season = sim.time.season;
      if (this.has('nuptial') && (season === 0 || season === 1) && this.population > 220 && this.foodUnits > this.population * 0.4 && this.flightYear !== sim.time.year) {
        if (rng.chance(0.1)) return rng.chance(0.55) ? 'male' : 'princess';
      }
      if (this.has('soldiers') && rng.chance(this.soldierRatio)) return 'soldier';
      return 'worker';
    }

    eclose(b) {
      if (this.broodAt.get(b.cell) === b) this.broodAt.delete(b.cell);
      b.alive = false;
      const a = this.addAnt(b.caste, b.x, b.y);
      a.callow = 1;
      this.stats.born++;
      if (b.caste === 'princess' || b.caste === 'male') a.task = 'rest';
      // a few first-time moments worth telling
      const sk = this.sim.storyKeeper;
      if (sk) {
        sk.firsts = sk.firsts || {};
        const key = b.caste;
        if (!sk.firsts[key]) {
          sk.firsts[key] = true;
          const txt = { worker: 'The first new worker has hatched! Pale and soft, she starts by nursing.', soldier: 'The first big-headed soldier has hatched.', princess: 'A winged princess has emerged from her cocoon.', male: 'The first winged male has emerged.' }[key];
          if (txt) AS.story.event(this.sim, txt, { kind: 'good', icon: key === 'soldier' ? '🛡' : key === 'worker' ? '🐣' : '🪽', x: a.x, y: a.y });
        }
      }
    }

    scanTrash() {
      const w = this.world, W = w.W, mat = w.mat, nest = this.nest;
      const t = this.sim.time.tick;
      if (t % 90 !== 0) return;
      // bounding box of the nest
      let x0 = W, x1 = 0, y0 = w.H, y1 = 0;
      for (const p of nest.tunnelPts) { if (p[0] < x0) x0 = p[0]; if (p[0] > x1) x1 = p[0]; if (p[1] < y0) y0 = p[1]; if (p[1] > y1) y1 = p[1]; }
      for (const c of nest.chambers) { x0 = Math.min(x0, c.cx - c.rx); x1 = Math.max(x1, c.cx + c.rx); y1 = Math.max(y1, c.cy + c.ry); }
      for (const e of nest.entrances) { x0 = Math.min(x0, e.x - 40); x1 = Math.max(x1, e.x + 40); y0 = Math.min(y0, w.surf[e.x] - 25); }
      x0 = Math.max(1, Math.floor(x0) - 4); x1 = Math.min(W - 2, Math.ceil(x1) + 4);
      y0 = Math.max(1, Math.floor(y0) - 4); y1 = Math.min(w.H - 2, Math.ceil(y1) + 4);
      const work = new Set();
      let count = 0;
      for (let y = y0; y <= y1; y++) {
        for (let x = x0; x <= x1; x++) {
          const i = y * W + x;
          const m = mat[i];
          if (m !== M.CORPSE && m !== M.WASTE && m !== M.FOOD) continue;
          const ch = nest.chamberMap[i];
          if (m === M.FOOD) {
            // stray food inside the nest (not in a chamber) gets tidied into the granary
            if (w.bg[i] === 0 || ch) continue;
          } else if (ch && nest.byId(ch) && nest.byId(ch).type === 'midden') continue;
          // refuse outside only counts when it's right by an entrance (the outdoor midden heap is further out)
          if (w.bg[i] === 0 && !nest.entrances.some((e) => Math.abs(x - e.x) < 16)) continue;
          count++;
          for (let k = 0; k < 8; k++) {
            const j = i + AS.NAV_DY[k] * W + AS.NAV_DX[k];
            if (AS.navWalkable(w, j)) work.add(j);
          }
        }
      }
      this.trashWork = Array.from(work);
      this.trashCount = count;
    }

    addSpot(x, y) {
      const s = this.foodSpots.find((f) => Math.abs(f.x - x) < 8);
      if (s) { s.s = Math.min(3, s.s + 0.6); s.x = x; s.y = y; }
      else this.foodSpots.push({ x, y, s: 1 });
    }

    // ---- Task allocation by age (young nurse, middle-aged dig, old forage) ----------------
    allocate() {
      const rng = this.sim.rand, nest = this.nest, sim = this.sim;
      const workers = this.ants.filter((a) => a.alive && a.caste === 'worker');
      const soldiers = this.ants.filter((a) => a.alive && a.caste === 'soldier');
      const pop = workers.length;
      const threats = sim.creatures ? sim.creatures.threatCount() : 0;
      const pr = this.priority;
      let nurse = this.brood.length > 0 ? AS.clamp(this.brood.length * 0.16 + this.pickupWork.length * 0.08 + 1, 1, pop * 0.4) : Math.min(1, pop);
      let dig = nest.frontier.length > 0 ? AS.clamp(nest.frontier.length * 0.35, 2, pop * 0.4) : 0;
      let trash = this.trashCount > 0 ? AS.clamp(this.trashCount * 0.35, 1, pop * 0.12) : 0;
      const need = AS.clamp(1 - this.foodUnits / (pop * 3 + 40), 0, 1);
      let forage = this.canForage ? pop * (0.22 + 0.25 * need) : 0;
      let scout = this.canForage ? Math.max(1, Math.round(pop * 0.035)) : 0;
      let defend = threats ? Math.min(pop * 0.5, threats * 12) : 0;
      nurse *= pr.nurse; dig *= pr.dig; forage *= pr.forage;
      const sum = nurse + dig + trash + forage + scout + defend;
      const scale = sum > pop ? pop / sum : 1;
      const want = {
        nurse: Math.round(nurse * scale), trash: Math.round(trash * scale), dig: Math.round(dig * scale),
        defend: Math.round(defend * scale), scout: Math.round(scout * scale), forage: Math.round(forage * scale),
      };
      workers.sort((a, b) => a.age - b.age);
      const order = ['nurse', 'trash', 'dig', 'defend', 'scout', 'forage'];
      const counts = { nurse: 0, trash: 0, dig: 0, defend: 0, scout: 0, forage: 0, rest: 0 };
      // youngest first into the order above; oldest end up foraging
      let k = 0;
      const assign = (a, task) => {
        if (a.carry && a.task !== task) { counts[a.task] = (counts[a.task] || 0) + 1; return; }
        if (a.task !== task) { a.task = task; a.state = ''; a.target = -1; a.dumpX = -1; }
        counts[task]++;
      };
      // foragers are drawn from the old end of the list
      const nForage = want.forage + want.scout;
      const young = workers.slice(0, Math.max(0, pop - nForage));
      const old = workers.slice(Math.max(0, pop - nForage));
      for (const t of ['nurse', 'trash', 'dig', 'defend']) {
        for (let n = 0; n < want[t] && k < young.length; n++) assign(young[k++], t);
      }
      while (k < young.length) assign(young[k++], 'rest');
      for (let j = 0; j < old.length; j++) assign(old[j], j < want.scout ? 'scout' : 'forage');
      for (const s of soldiers) {
        if (s.carry) continue;
        const t = threats ? 'defend' : (rng.chance(0.5) ? 'dig' : 'rest');
        if (s.task !== t && !(s.task === 'dig' && t === 'rest')) { s.task = t; s.state = ''; }
      }
      // queen founding: dig her chamber alone
      if (this.queen && this.queen.alive) {
        const qc = nest.ofType('queen')[0];
        const dugQ = qc && qc.cells.some((i) => this.world.mat[i] === M.AIR);
        this.queen.task = pop === 0 && !dugQ ? 'dig' : 'queen';
      }
      this.taskCounts = counts;
    }

    // ---- Nuptial flight -------------------------------------------------------------------
    checkFlight() {
      const sim = this.sim, time = sim.time, weather = sim.weather;
      const alates = this.ants.filter((a) => a.alive && (a.caste === 'male' || a.caste === 'princess'));
      if (this.flightActive) {
        if (!alates.some((a) => a.task === 'flight')) this.flightActive = false;
        return;
      }
      if (alates.length < 6 || this.flightYear === time.year) return;
      const goodDay = (time.season === 1 || (time.season === 0 && time.dayOfSeason > 6)) && time.hour > 10 && time.hour < 16 &&
        weather.rain < 0.02 && weather.wind < 0.5 && weather.temp > 17;
      if (goodDay && sim.rand.chance(0.04)) {
        this.flightYear = time.year;
        this.flightActive = true;
        this.stats.flights++;
        for (const a of alates) { a.task = 'flight'; a.state = ''; }
        AS.bus.emit('banner', { text: 'NUPTIAL FLIGHT', sub: `${alates.length} winged princesses and males take to the sky.`, kind: 'good' });
        const e = this.nest.entrances[0];
        AS.story.event(sim, `Nuptial flight! ${alates.length} winged princesses and males take to the sky.`, { kind: 'good', icon: '🪽', x: e && e.x, y: e && e.y - 10, major: true });
      }
    }

    dailyRecord() {
      const t = this.sim.time;
      this.history.push({ day: t.day - this.sim.startDay + 1, ants: this.population, brood: this.brood.filter((b) => b.alive).length, food: this.foodUnits, nest: Math.round(this.nest.pct * 100) });
      if (this.history.length > 400) this.history.shift();
    }

    antAt(x, y, r = 3) {
      let best = null, bd = r * r + 0.01;
      for (const a of this.ants) {
        if (!a.alive) continue;
        const d = (a.x - x) ** 2 + (a.y - y) ** 2;
        if (d < bd) { bd = d; best = a; }
      }
      return best;
    }
    broodNear(x, y, r = 2) {
      let best = null, bd = r * r + 0.01;
      for (const b of this.brood) {
        if (!b.alive || b.carried) continue;
        const d = (b.x - x) ** 2 + (b.y - y) ** 2;
        if (d < bd) { bd = d; best = b; }
      }
      return best;
    }

    // ---- Drawing -----------------------------------------------------------------------------
    draw(r) {
      const sp = this.species;
      const myrm = sp.latin.startsWith('Messor') || sp.latin.startsWith('Solenopsis') || sp.latin.startsWith('Pogonomyrmex');
      const C = AS.hexU32;
      const egg = C('#f6f2e6'), larva = C('#f0e5c6'), larva2 = C('#ddcaa0'), pupa = myrm ? C('#eee6d6') : C('#d6bd86'), pupa2 = myrm ? C('#cfc5b0') : C('#bfa36c');
      for (const b of this.brood) {
        if (!b.alive || b.carried) continue;
        if (!r.inView(b.x, b.y)) continue;
        const big = b.caste !== 'worker';
        if (b.stage === STAGE.EGG) { r.plot(b.x, b.y, egg); if (big) r.plot(b.x + 1, b.y, egg); }
        else if (b.stage === STAGE.LARVA) { r.plot(b.x, b.y, larva); r.plot(b.x + 1, b.y, b.hungry ? larva2 : larva); if (big) r.plot(b.x - 1, b.y, larva2); }
        else { r.plot(b.x, b.y, pupa); r.plot(b.x + 1, b.y, pupa2); if (big) { r.plot(b.x, b.y - 1, pupa); r.plot(b.x + 1, b.y - 1, pupa); } }
      }
      for (const a of this.ants) if (a.alive && r.inView(a.x, a.y, 6)) AS.drawAnt(r, a, this);
    }
  }
  AS.Colony = Colony;
})(window.AS);
