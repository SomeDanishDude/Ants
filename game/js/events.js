'use strict';
// Random event director: every in-game hour each possible event rolls the (true random) dice.
(function (AS) {
  const M = AS.M, F = AS.FOOD;

  // rate = expected occurrences per in-game day, per season [spring, summer, autumn, winter]
  const EVENTS = [
    { id: 'deadInsect', rate: [1.4, 1.6, 1.1, 0.15], fn: 'deadInsect' },
    { id: 'fruitfall', rate: [0.05, 0.35, 0.6, 0.02], fn: 'fruitfall' },
    { id: 'spider', rate: [0.22, 0.3, 0.22, 0.03], fn: 'spider', minPop: 30 },
    { id: 'bird', rate: [0.5, 0.6, 0.45, 0.25], fn: 'bird', day: true, minPop: 15 },
    { id: 'centipede', rate: [0.05, 0.1, 0.09, 0.01], fn: 'centipede', minPop: 60 },
    { id: 'raid', rate: [0.03, 0.07, 0.05, 0], fn: 'raid', minPop: 120 },
    { id: 'mole', rate: [0.03, 0.025, 0.035, 0.01], fn: 'mole', minPop: 60 },
    { id: 'heatwave', rate: [0.01, 0.12, 0.02, 0], fn: 'heatwave' },
    { id: 'drought', rate: [0.01, 0.05, 0.03, 0], fn: 'drought', dryBias: true },
    { id: 'coldSnap', rate: [0.06, 0.0, 0.07, 0.08], fn: 'coldSnap' },
    { id: 'cloudburst', rate: [0.04, 0.05, 0.04, 0.02], fn: 'cloudburst', stormBias: true },
    { id: 'mast', rate: [0, 0.03, 0.12, 0], fn: 'mast' },
    { id: 'windstorm', rate: [0.04, 0.03, 0.06, 0.05], fn: 'windstorm' },
  ];
  AS.EVENT_LIST = EVENTS;

  class Events {
    constructor(sim) {
      this.sim = sim;
      this.mastDays = 0;
      this.droughtDays = 0;
      this.tempShift = 0;
      this.shiftTarget = 0;
      this.shiftDays = 0;
      this.lastHour = -1;
      this.recentRain = 0;
      this.enabled = true;
      this.wormCooldown = 0;
    }

    update() {
      const sim = this.sim, dt = 1 / AS.DAY_TICKS;
      if (this.mastDays > 0) this.mastDays -= dt;
      if (this.droughtDays > 0) this.droughtDays -= dt;
      if (this.shiftDays > 0) { this.shiftDays -= dt; if (this.shiftDays <= 0) this.shiftTarget = 0; }
      this.tempShift += (this.shiftTarget - this.tempShift) * 0.0015;
      if (sim.weather.rain > 0.3) this.recentRain = 0.5; else if (this.recentRain > 0) this.recentRain -= dt;
      if (this.wormCooldown > 0) this.wormCooldown -= dt;
      this.smallPrey(dt);
      const hour = Math.floor(sim.time.tick / AS.HOUR_TICKS);
      if (hour === this.lastHour) return;
      this.lastHour = hour;
      if (!this.enabled) return;
      this.roll();
    }

    roll() {
      const sim = this.sim, rng = sim.rand, season = sim.time.season;
      const pop = sim.colony ? sim.colony.population : 0;
      const clim = sim.biome.climate;
      for (const ev of EVENTS) {
        let rate = ev.rate[season];
        if (!rate) continue;
        if (ev.minPop && pop < ev.minPop) continue;
        if (ev.day && sim.time.daylight < 0.4) continue;
        if (ev.dryBias) rate *= 0.4 + (1 - clim.humidity) * 2;
        if (ev.stormBias) rate *= 0.5 + clim.storm[season] * 3;
        if (season === 3 && !clim.snow) rate = Math.max(rate, ev.rate[0] * 0.6);
        if (rng.chance(rate / 24)) this[ev.fn]();
      }
      // worms surface after heavy rain
      if (this.recentRain > 0 && sim.weather.rain < 0.15 && this.wormCooldown <= 0 && rng.chance(0.25)) this.worms();
    }

    // The everyday food of most ants: springtails, aphids, mites and small caterpillars living in
    // the vegetation. They turn up all the time (except in a cold winter), more where it's humid.
    smallPrey(dt) {
      const sim = this.sim, w = sim.world, rng = sim.rand;
      const season = sim.time.season, clim = sim.biome.climate;
      let sf = [1, 1.4, 0.9, 0.1][season];
      if (season === 3 && !clim.snow) sf = 0.6;
      if (sim.weather.temp < 3) sf *= 0.2;
      if (this.droughtDays > 0) sf *= 0.4;
      const perDay = (w.W / 100) * 12 * sf * (0.5 + clim.humidity);
      this.preyAcc = (this.preyAcc || 0) + perDay * dt;
      if (this.preyAcc < 1) return;
      this.preyAcc -= 1;
      const plants = sim.plants.list;
      const p = plants.length ? plants[rng.int(plants.length)] : null;
      const x = AS.clamp(Math.round(p && p.alive ? p.x + rng.range(-5, 5) : rng.int(w.W)), 1, w.W - 2);
      const y = w.groundAir(x);
      const i = y * w.W + x;
      if (w.mat[i] === M.AIR) w.set(i, M.FOOD, F.INSECT);
    }

    trigger(id) { if (this[id]) this[id](); }

    say(text, kind = 'info', banner = null, loc = {}) {
      AS.story.event(this.sim, text, Object.assign({ kind, major: !!banner }, loc));
      if (banner) AS.bus.emit('banner', { text: banner, sub: text, kind });
    }

    nestX() { const e = this.sim.nest && this.sim.nest.entrances[0]; return e ? e.x : this.sim.world.W / 2; }

    // ---- individual events ------------------------------------------------------------------
    deadInsect(x) {
      const sim = this.sim, w = sim.world, rng = sim.rand;
      if (x === undefined) x = AS.clamp(Math.round(this.nestX() + rng.range(-1, 1) * rng.range(30, 380)), 10, w.W - 10);
      const kinds = ['beetle', 'grasshopper', 'moth', 'caterpillar', 'cricket', 'fly'];
      const kind = rng.pick(kinds);
      const n = { beetle: 16, grasshopper: 22, moth: 12, caterpillar: 14, cricket: 18, fly: 5 }[kind] + rng.irange(-3, 5);
      this.foodCluster(x, n, F.INSECT, 3);
      this.say(`A dead ${kind} lies on the ground ${Math.abs(x - this.nestX()) < 60 ? 'near the nest' : 'out in the open'}.`, 'info', null,
        { x, y: w.groundAir(x), icon: kind === 'beetle' ? '🪲' : kind === 'caterpillar' ? '🐛' : kind === 'fly' ? '🪰' : kind === 'moth' ? '🦋' : '🦗', label: `dead ${kind}` });
    }

    foodCluster(x, n, type, spread) {
      const w = this.sim.world, rng = this.sim.rand;
      for (let k = 0; k < n; k++) {
        const xx = AS.clamp(Math.round(x + rng.range(-spread, spread)), 1, w.W - 2);
        const yy = w.groundAir(xx) - rng.irange(0, 3);
        const i = yy * w.W + xx;
        if (w.inb(xx, yy) && w.mat[i] === M.AIR) w.set(i, M.FOOD, type);
      }
    }

    fruitfall() {
      const sim = this.sim, rng = sim.rand;
      const trees = sim.plants.list.filter((p) => p.alive && (p.kind === 'tree' || p.kind === 'bush' || p.kind === 'olive' || p.kind === 'palm'));
      if (!trees.length) return;
      const p = rng.pick(trees);
      const n = rng.irange(4, 12);
      for (let k = 0; k < n; k++) sim.plants.dropFood(p, rng);
      this.say(`Ripe fruit falls from a ${p.kind === 'tree' ? (p.tree || 'tree') + ' tree' : p.kind}.`, 'info', null, { x: p.x, y: p.y - 4, icon: '🍎' });
    }

    spider(x) {
      const c = this.sim.creatures.spawn('spider', x);
      this.say('A wolf spider is hunting near the colony!', 'bad', null, { x: c.x, y: c.y, icon: '🕷', major: true, label: 'wolf spider' });
      return c;
    }
    bird() { this.sim.creatures.spawn('bird'); }
    centipede(x) {
      const c = this.sim.creatures.spawn('centipede', x);
      this.say('A centipede is looking for a way into the nest!', 'bad', 'INTRUDER', { x: c.x, y: c.y, icon: '🐛', label: 'centipede' });
      return c;
    }
    raid() {
      const sim = this.sim, w = sim.world, rng = sim.rand;
      const side = rng.chance(0.5) ? 3 : w.W - 4;
      const n = rng.irange(10, 26) + Math.min(30, Math.floor(sim.colony.population / 40));
      sim.creatures.raidActive = true;
      for (let k = 0; k < n; k++) sim.creatures.spawn('raider', side + (side < 10 ? -1 : 1) * rng.irange(0, 3), undefined, { acc: -k * 1.2 });
      AS.bus.emit('banner', { text: 'RAIDERS!', sub: `${n} ants from a rival colony are marching on the nest.`, kind: 'bad' });
      AS.story.event(sim, `${n} raiders from a rival colony are marching on the nest!`, { kind: 'bad', icon: '⚔', x: side, y: w.groundAir(side), major: true, label: `${n} raiders` });
    }
    mole(y) {
      const sim = this.sim, w = sim.world, rng = sim.rand;
      const side = rng.chance(0.5) ? -4 : w.W + 4;
      const yy = y ?? Math.round(w.surfBase + rng.range(30, Math.min(220, w.waterTable - w.surfBase - 30)));
      const c = sim.creatures.spawn('mole', side, yy);
      c.dir = side < 0 ? 1 : -1;
      AS.bus.emit('banner', { text: 'A MOLE IS TUNNELING', sub: 'Something big is digging through the soil...', kind: 'bad' });
      AS.story.event(sim, 'A mole is tunneling toward the nest!', { kind: 'bad', icon: '🦔', x: AS.clamp(side, 4, w.W - 5), y: yy, major: true, label: 'mole' });
    }
    worms() {
      const sim = this.sim, w = sim.world, rng = sim.rand;
      this.wormCooldown = 1.5;
      const n = rng.irange(2, 7);
      let first = null;
      for (let k = 0; k < n; k++) {
        const x = AS.clamp(Math.round(this.nestX() + rng.range(-260, 260)), 5, w.W - 5);
        const c = sim.creatures.spawn('worm', x, w.groundAir(x), { dir: rng.sign() });
        if (!first || Math.abs(c.x - this.nestX()) < Math.abs(first.x - this.nestX())) first = c;
      }
      this.say(`${n} earthworms crawled out of the soaked ground.`, 'info', null, { x: first.x, y: first.y, icon: '🪱', label: 'worm' });
    }
    heatwave() {
      const sim = this.sim, rng = sim.rand;
      sim.weather.force('heat', rng.range(1, 3));
      this.shiftTarget = rng.range(3, 6); this.shiftDays = rng.range(1, 3);
      this.say('A heatwave rolls in. The surface is scorching.', 'bad', 'HEATWAVE', { icon: '🔥' });
    }
    drought() {
      const rng = this.sim.rand;
      this.droughtDays = rng.range(4, 11);
      this.say('Drought: the rains have stopped coming.', 'bad', 'DROUGHT', { icon: '🏜' });
    }
    coldSnap() {
      const rng = this.sim.rand;
      this.shiftTarget = -rng.range(6, 11); this.shiftDays = rng.range(0.8, 2);
      this.say('A sudden cold snap chills the land.', 'bad', 'COLD SNAP', { icon: '❄' });
    }
    cloudburst() {
      const sim = this.sim;
      sim.weather.next = 'deluge';
      sim.weather.timeLeft = Math.min(sim.weather.timeLeft, 0.12);
      sim.weather.warned = false;
    }
    mast() {
      this.mastDays = this.sim.rand.range(3, 7);
      this.say('A mast year: plants are dropping seeds in abundance!', 'good', null, { icon: '🌰' });
    }
    windstorm() {
      const sim = this.sim, rng = sim.rand;
      sim.weather.force('windy', rng.range(0.2, 0.5));
      const trees = sim.plants.list.filter((p) => p.alive && (p.kind === 'tree' || p.kind === 'bush' || p.kind === 'olive' || p.kind === 'palm'));
      for (let k = 0; k < 4 && trees.length; k++) {
        const p = rng.pick(trees), n = rng.irange(2, 6);
        for (let j = 0; j < n; j++) sim.plants.dropFood(p, rng);
      }
      this.say('Strong winds shake seeds and fruit loose.', 'info', null, { icon: '🌬' });
    }
  }
  AS.Events = Events;
})(window.AS);
