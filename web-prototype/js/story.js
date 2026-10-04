'use strict';
// Story: the colony chronicle. Turns simulation happenings into located, clickable events with
// world markers, milestones, grouped death reports, disaster detection and a director camera.
(function (AS) {
  const M = AS.M;

  const ROLE_NAMES = { dig: 'digger', forage: 'forager', scout: 'scout', nurse: 'nurse', trash: 'cleaner', defend: 'defender', rest: 'worker', queen: 'queen', flight: 'winged ant' };
  const MILESTONES_POP = [25, 50, 100, 250, 500, 750, 1000, 1500, 2000, 3000];
  const MILESTONES_EGGS = [100, 500, 1000, 2500, 5000, 10000];

  AS.story = {
    // Record an event. opts: { kind: info|good|bad|warn, x, y, icon, major, label }
    event(sim, text, opts = {}) {
      if (!sim || !sim.chronicle) return null;
      const e = {
        day: sim.dayNumber, clock: sim.time.clock(), text,
        kind: opts.kind || 'info', icon: opts.icon || '•',
        x: opts.x !== undefined ? Math.round(opts.x) : undefined,
        y: opts.y !== undefined ? Math.round(opts.y) : undefined,
        major: !!opts.major,
      };
      sim.chronicle.push(e);
      if (sim.chronicle.length > 500) sim.chronicle.shift();
      if (e.x !== undefined && sim.renderer) {
        sim.renderer.markers.push({ x: e.x, y: e.y, icon: e.icon, label: opts.label || '', kind: e.kind, t: 420, T: 420 });
      }
      AS.bus.emit('story', e);
      return e;
    },
    roleName(a) { return a.caste === 'worker' ? (ROLE_NAMES[a.task] || 'worker') : a.caste === 'soldier' ? 'soldier' : a.caste === 'queen' ? 'queen' : 'winged ant'; },
  };

  // Per-sim bookkeeping, attached lazily
  class StoryKeeper {
    constructor(sim) {
      this.sim = sim;
      this.deaths = new Map();    // cause -> { n, x, y, who }
      this.flushAt = 0;
      this.popMile = 0;
      this.eggMile = 0;
      this.eggs = 0;
      this.firstBorn = false;
      this.chamberDone = new Set();
      this.chamberPlanned = new Set();
      this.lastFlood = {};
      this.lastCave = {};
      this.collapseSeen = 0;
      this.starvingTold = false;
      this.firsts = {};
      // things that already exist at the start aren't news
      if (sim.nest) for (const c of sim.nest.chambers) { this.chamberPlanned.add(c.id); if (c.type === 'queen') this.chamberDone.add(c.id); }
      const pop = sim.colony ? sim.colony.population : 0;
      while (this.popMile < MILESTONES_POP.length && pop >= MILESTONES_POP[this.popMile]) this.popMile++;
    }
    save() { return { eggs: this.eggs, eggMile: this.eggMile, popMile: this.popMile, firsts: this.firsts, done: [...this.chamberDone], planned: [...this.chamberPlanned] }; }
    load(o) {
      if (!o) return;
      this.eggs = o.eggs || 0; this.eggMile = o.eggMile || 0; this.popMile = o.popMile || 0; this.firsts = o.firsts || {};
      this.chamberDone = new Set(o.done || []); this.chamberPlanned = new Set(o.planned || []);
    }

    death(a, cause) {
      if (cause === 'flew away') return;
      const k = cause;
      let d = this.deaths.get(k);
      if (!d) { d = { n: 0, x: a.x, y: a.y, who: [] }; this.deaths.set(k, d); }
      d.n++; d.x = a.x; d.y = a.y;
      if (d.who.length < 3) d.who.push(AS.story.roleName(a));
      if (this.sim.renderer && this.sim.renderer.inView(a.x, a.y, 10)) {
        this.sim.renderer.effects.push({ k: 'soul', x: a.x, y: a.y - 2, t: 70, T: 70 });
      }
      if (a.caste === 'queen') this.flush(true);
    }

    flush(force) {
      const sim = this.sim;
      if (!force && sim.time.tick < this.flushAt) return;
      this.flushAt = sim.time.tick + Math.round(AS.HOUR_TICKS * 0.75);
      for (const [cause, d] of this.deaths) {
        const where = placeName(sim, d.x, d.y);
        const big = d.n >= 5;
        let text;
        if (d.n === 1) text = `A ${d.who[0]} ${verb(cause, false)}${where}.`;
        else text = `${d.n} ants ${verb(cause, true)}${where}.`;
        const icon = cause.includes('drown') ? '💧' : cause.includes('cave') || cause.includes('crushed') ? '⛰' : cause.includes('eaten') || cause.includes('raider') ? '⚔' : cause.includes('starv') ? '🍂' : cause.includes('old') ? '⌛' : cause.includes('froze') ? '❄' : cause.includes('lightning') ? '⚡' : '✝';
        if (cause === 'old age' && d.n < 3) continue;   // quiet passings aren't news
        AS.story.event(sim, text, { kind: cause === 'old age' ? 'info' : 'bad', x: d.x, y: d.y, icon, major: big, label: d.n > 1 ? `${d.n} dead` : '' });
      }
      this.deaths.clear();
    }

    // checked every 30 ticks by the colony
    update() {
      const sim = this.sim, col = sim.colony, nest = sim.nest, w = sim.world;
      this.flush(false);
      // milestones
      const pop = col.population;
      while (this.popMile < MILESTONES_POP.length && pop >= MILESTONES_POP[this.popMile]) {
        const m = MILESTONES_POP[this.popMile++];
        const q = col.queen;
        AS.story.event(sim, `The colony has grown to ${m} ants!`, { kind: 'good', icon: '🎉', major: m >= 100, x: q ? q.x : undefined, y: q ? q.y : undefined });
        if (m >= 100) AS.bus.emit('banner', { text: `${m} ANTS`, sub: `Day ${sim.dayNumber}: the colony keeps growing.`, kind: 'good' });
      }
      while (this.eggMile < MILESTONES_EGGS.length && this.eggs >= MILESTONES_EGGS[this.eggMile]) {
        const m = MILESTONES_EGGS[this.eggMile++];
        const q = col.queen;
        AS.story.event(sim, `The queen has laid her ${m.toLocaleString()}th egg.`, { kind: 'good', icon: '♛', x: q && q.x, y: q && q.y });
      }
      // chambers planned / finished
      for (const c of nest.chambers) {
        if (!this.chamberPlanned.has(c.id)) {
          this.chamberPlanned.add(c.id);
          if (sim.time.tick > 60) AS.story.event(sim, `The colony starts digging a new ${AS.CHAMBER_TYPES[c.type].name.toLowerCase()}.`, { icon: '⛏', x: c.cx, y: c.cy });
        }
        if (!this.chamberDone.has(c.id)) {
          let dug = 0;
          for (const i of c.cells) { const m = w.mat[i]; if (m === M.AIR || m === M.WATER || m === M.FOOD || m === M.CORPSE || m === M.WASTE) dug++; }
          if (dug >= c.cells.length * 0.97) {
            this.chamberDone.add(c.id);
            if (sim.time.tick > 60) AS.story.event(sim, `The new ${AS.CHAMBER_TYPES[c.type].name.toLowerCase()} is finished.`, { kind: 'good', icon: AS.CHAMBER_TYPES[c.type].icon, x: c.cx, y: c.cy });
          }
        }
      }
      // flooding chambers
      if ((sim.time.tick % 240) === 0) {
        for (const c of nest.chambers) {
          let water = 0;
          for (const i of c.cells) if (w.mat[i] === M.WATER) water++;
          const last = this.lastFlood[c.id] || -1e9;
          if (water > c.cells.length * 0.18 && sim.time.tick - last > AS.DAY_TICKS * 0.5) {
            this.lastFlood[c.id] = sim.time.tick;
            AS.story.event(sim, `The ${AS.CHAMBER_TYPES[c.type].name.toLowerCase()} is flooding!`, { kind: 'bad', icon: '🌊', x: c.cx, y: c.cy, major: c.type === 'brood' || c.type === 'queen' });
          }
        }
      }
      // starvation
      if (col.starving > 0.3 && !this.starvingTold) {
        this.starvingTold = true;
        AS.story.event(sim, 'The colony is starving! Foragers can\'t bring in enough food.', { kind: 'bad', icon: '🍂', major: true });
      } else if (col.starving === 0) this.starvingTold = false;
    }

    // a cave-in happened at cell i (called from physics)
    caveIn(i) {
      const sim = this.sim, w = sim.world, nest = sim.nest;
      if (!nest) return;
      const id = nest.chamberMap[i];
      const planned = w.flags[i] & AS.FLAG.PLAN;
      if (!id && !planned) return;
      const key = id || 'tunnel';
      const last = this.lastCave[key] || -1e9;
      if (sim.time.tick - last < AS.HOUR_TICKS * 3) return;
      this.lastCave[key] = sim.time.tick;
      const x = i % w.W, y = (i / w.W) | 0;
      const where = id ? `the ${AS.CHAMBER_TYPES[nest.byId(id).type].name.toLowerCase()}` : 'a tunnel';
      AS.story.event(sim, `Cave-in in ${where}!`, { kind: 'bad', icon: '⛰', x, y });
    }
  }
  AS.StoryKeeper = StoryKeeper;

  function verb(cause, plural) {
    const be = plural ? 'were' : 'was';
    if (cause === 'drowned') return 'drowned';
    if (cause === 'starvation') return 'starved';
    if (cause === 'old age') return 'died of old age';
    if (cause === 'froze') return 'froze to death';
    if (cause === 'heatstroke') return 'died of heatstroke';
    if (cause === 'lightning') return be + ' struck by lightning';
    if (cause.startsWith('crushed')) return be + ' crushed in a cave-in';
    if (cause.startsWith('eaten by')) return be + ' ' + cause;
    if (cause === 'killed by raiders') return be + ' killed by raiders';
    return 'died (' + cause + ')';
  }
  function placeName(sim, x, y) {
    const w = sim.world;
    if (!w.inb(x, y)) return '';
    const c = sim.nest && sim.nest.chamberAt(x, y);
    if (c) return ` in the ${AS.CHAMBER_TYPES[c.type].name.toLowerCase()}`;
    if (w.bg[y * w.W + x] === 0) return ' outside';
    return ' in the tunnels';
  }

  // ---- Director camera: follows the most interesting thing going on -----------------------------
  class Director {
    constructor(game) {
      this.game = game;
      this.on = false;
      this.until = 0;
      this.target = null;
      this.reason = '';
      AS.bus.on('story', (e) => {
        if (!this.on || e.x === undefined) return;
        const now = performance.now();
        if (e.major || e.kind === 'bad' || now > this.until) {
          this.target = { x: e.x, y: e.y, alive: true };
          this.reason = e.text;
          this.until = now + (e.major ? 14000 : 8000);
        }
      });
    }
    toggle(v) {
      this.on = v === undefined ? !this.on : v;
      if (!this.on) { this.game.renderer.follow = null; this.target = null; }
      else this.until = 0;
      return this.on;
    }
    frame() {
      if (!this.on) return;
      const g = this.game, sim = g.sim, r = g.renderer;
      if (!sim) return;
      const now = performance.now();
      // an active fight beats everything
      const fight = sim.creatures.list.find((c) => c.alive && c.threat && c.type !== 'bird' && c.type !== 'worm');
      if (fight && (!this.target || this.target !== fight) && now > this.until - 4000) {
        this.target = fight; this.reason = `${AS.CREATURES[fight.type].name} attack`; this.until = now + 9000;
      }
      if (!this.target || now > this.until || this.target.alive === false) this.pick();
      r.follow = this.target;
    }
    pick() {
      const sim = this.game.sim, col = sim.colony, rng = sim.rand, w = sim.world;
      const alive = col.ants.filter((a) => a.alive);
      const options = [];
      const q = col.queen;
      if (q && q.alive) options.push([q, 'The queen', 2]);
      const carrying = alive.filter((a) => a.carry === AS.CARRY.FOOD && w.bg[a.y * w.W + a.x] === 0);
      if (carrying.length) options.push([rng.pick(carrying), 'A forager bringing food home', 3]);
      const diggers = alive.filter((a) => a.task === 'dig' && a.digT > 0);
      if (diggers.length) options.push([rng.pick(diggers), 'A digger at work', 2]);
      const nurses = alive.filter((a) => a.carry === AS.CARRY.BROOD);
      if (nurses.length) options.push([rng.pick(nurses), 'A nurse carrying brood', 3]);
      const scouts = alive.filter((a) => a.task === 'scout' && w.bg[a.y * w.W + a.x] === 0);
      if (scouts.length) options.push([rng.pick(scouts), 'A scout exploring', 2]);
      const e = sim.nest.entrances[0];
      if (e) options.push([{ x: e.x, y: w.surf[e.x] + 25, alive: true }, 'The nest', 1]);
      if (!options.length) return;
      let tot = 0; for (const o of options) tot += o[2];
      let r = rng.next() * tot;
      for (const o of options) { r -= o[2]; if (r <= 0) { this.target = o[0]; this.reason = o[1]; break; } }
      this.until = performance.now() + rng.range(9000, 15000);
    }
  }
  AS.Director = Director;
})(window.AS);
