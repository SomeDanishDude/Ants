'use strict';
// Other animals: spiders, centipedes, moles, birds, earthworms and raiding rival ants.
(function (AS) {
  const M = AS.M, P = AS.MP, F = AS.F;
  const C = AS.hexU32;

  const DEF = {
    spider: { name: 'Wolf spider', hp: 55, speed: 0.24, bite: 2.6, cd: 40, appetite: [2, 6], food: 12, reach: 2.5 },
    centipede: { name: 'Centipede', hp: 85, speed: 0.17, bite: 2.2, cd: 30, appetite: [5, 10], food: 16, reach: 2.5 },
    mole: { name: 'Mole', hp: 600, speed: 0.07, bite: 12, cd: 12, appetite: [99, 99], food: 0, reach: 5 },
    bird: { name: 'Bird', hp: 999, speed: 0.9, bite: 99, cd: 1, appetite: [1, 2], food: 0, reach: 3 },
    worm: { name: 'Earthworm', hp: 8, speed: 0.04, bite: 0, cd: 999, appetite: [0, 0], food: 6, reach: 0 },
    raider: { name: 'Raider ant', hp: 2.4, speed: 0.21, bite: 0.9, cd: 18, appetite: [2, 4], food: 1, reach: 1.6 },
  };
  AS.CREATURES = DEF;

  class Creatures {
    constructor(sim) {
      this.sim = sim;
      this.list = [];
      this.nextId = 1;
      this.raiderSprites = null;
    }

    threatCount() { let n = 0; for (const c of this.list) if (c.alive && c.threat) n++; return n; }

    nearest(x, y, r) {
      let best = null, bd = r * r + 0.01;
      for (const c of this.list) {
        if (!c.alive || c.type === 'bird' || c.type === 'worm') continue;
        const d = (c.x - x) ** 2 + (c.y - y) ** 2;
        if (d < bd) { bd = d; best = c; }
      }
      return best;
    }
    at(x, y, r = 4) {
      let best = null, bd = r * r + 0.01;
      for (const c of this.list) {
        if (!c.alive) continue;
        const d = (c.x - x) ** 2 + (c.y - y) ** 2;
        if (d < bd) { bd = d; best = c; }
      }
      return best;
    }

    spawn(type, x, y, extra = {}) {
      const sim = this.sim, w = sim.world, rng = sim.rand;
      const d = DEF[type];
      if (x === undefined) x = rng.chance(0.5) ? 4 : w.W - 5;
      if (y === undefined) y = type === 'bird' ? rng.range(25, w.surfBase * 0.5) : w.groundAir(x | 0);
      const c = Object.assign({
        id: this.nextId++, type, x, y, fx: x, fy: y, hp: d.hp, maxHp: d.hp, alive: true,
        dir: x < w.W / 2 ? 1 : -1, acc: 0, cd: 0, ate: 0, appetite: rng.irange(d.appetite[0], d.appetite[1]),
        age: 0, state: 'approach', trail: [], frame: 0, threat: false, target: null, carry: null,
      }, extra);
      if (type === 'mole') { c.fy = y; c.wob = rng.range(0, 6); }
      this.list.push(c);
      return c;
    }

    lightningAt(x, y) {
      for (const c of this.list) if (c.alive && c.type !== 'mole' && Math.abs(c.x - x) < 6 && Math.abs(c.y - y) < 8) this.die(c, 'lightning');
    }

    die(c, cause) {
      if (!c.alive) return;
      c.alive = false;
      const w = this.sim.world, d = DEF[c.type];
      if (c.carry && c.carry.alive) { this.sim.colony.placeBrood(c.carry, c.x | 0, c.y | 0, null); }
      // the corpse becomes food
      const n = d.food;
      const ft = c.type === 'worm' ? AS.FOOD.WORM : AS.FOOD.INSECT;
      for (let k = 0; k < n; k++) {
        const x = Math.round(c.x + this.sim.rand.range(-2.5, 2.5)), y = Math.round(c.y + this.sim.rand.range(-2.5, 0.5));
        if (w.inb(x, y) && w.mat[y * w.W + x] === M.AIR) w.set(y * w.W + x, M.FOOD, ft);
      }
      const sim = this.sim;
      if (c.type === 'raider') { if (cause === 'ants') this.raidKilled = (this.raidKilled || 0) + 1; return; }
      if (cause !== 'ants') {
        if (c.type === 'worm') AS.story.event(sim, 'An earthworm dried out in the sun. Free food!', { icon: '🪱', x: c.x, y: c.y });
        return;
      }
      const helpers = sim.colony ? sim.colony.ants.filter((a) => a.alive && Math.abs(a.x - c.x) < 4 && Math.abs(a.y - c.y) < 4).length : 0;
      const txt = c.type === 'worm'
        ? `${helpers > 1 ? helpers + ' ants' : 'The ants'} killed an earthworm. A feast for the colony!`
        : `The ants took down a ${d.name.toLowerCase()}! Its body becomes ${n} pieces of food.`;
      AS.story.event(sim, txt, { kind: 'good', icon: c.type === 'worm' ? '🪱' : '⚔', x: c.x, y: c.y, major: c.type !== 'worm', label: `+${n} food` });
    }

    // raids end with a tally instead of one message per raider
    checkRaidOver() {
      if (!this.raidActive) return;
      if (this.list.some((c) => c.alive && c.type === 'raider')) return;
      this.raidActive = false;
      const k = this.raidKilled || 0;
      this.raidKilled = 0;
      const e = this.sim.nest.entrances[0];
      AS.story.event(this.sim, k ? `The raid is over: the colony killed ${k} raiders.` : 'The raiders have withdrawn.', { kind: k ? 'good' : 'info', icon: '⚔', x: e && e.x, y: e && e.y, major: true });
    }

    update() {
      const sim = this.sim;
      if (!this.list.length) return;
      for (const c of this.list) {
        if (!c.alive) continue;
        c.age++;
        switch (c.type) {
          case 'spider': this.hunter(c, false); break;
          case 'centipede': this.hunter(c, true); break;
          case 'raider': this.hunter(c, true); break;
          case 'mole': this.mole(c); break;
          case 'bird': this.bird(c); break;
          case 'worm': this.worm(c); break;
        }
        if (c.hp <= 0 && c.alive) this.die(c, (c.antDmg || 0) > 0.3 ? 'ants' : 'sun');
      }
      if ((sim.time.tick % 300) === 0) { this.list = this.list.filter((c) => c.alive); this.checkRaidOver(); }
    }

    nearNest(c, r = 70) {
      for (const e of this.sim.nest.entrances) if (Math.abs(e.x - c.x) < r) return true;
      return false;
    }

    // Ants swarm whatever is next to them
    antsBite(c) {
      const col = this.sim.colony;
      if (!col) return;
      let dmg = 0;
      for (const a of col.ants) {
        if (!a.alive || a.caste === 'male' || a.caste === 'princess') continue;
        const dx = a.x - c.x, dy = a.y - c.y;
        if (dx * dx + dy * dy <= 6) dmg += (a.caste === 'soldier' ? 0.06 : a.task === 'defend' ? 0.035 : 0.012) * this.sim.species.strength;
      }
      c.hp -= dmg;
      c.antDmg = (c.antDmg || 0) + dmg;
    }

    biteAnt(c, d) {
      const col = this.sim.colony;
      if (!col || c.cd > 0) return false;
      let best = null, bd = d.reach * d.reach + 0.01;
      for (const a of col.ants) {
        if (!a.alive) continue;
        const dd = (a.x - c.x) ** 2 + (a.y - c.y) ** 2;
        if (dd < bd) { bd = dd; best = a; }
      }
      if (!best) return false;
      c.cd = d.cd;
      best.hp -= d.bite;
      this.sim.renderer && this.sim.renderer.effects.push({ k: 'ring', x: best.x, y: best.y, t: 10, T: 10, r0: 1.5, c: 'rgba(230,80,60,0.8)' });
      if (best.hp <= 0) {
        col.kill(best, c.type === 'raider' ? 'killed by raiders' : 'eaten by a ' + DEF[c.type].name.toLowerCase());
        c.ate++;
      }
      return true;
    }

    stepNav(c, f) {
      const sim = this.sim, nav = sim.nav, w = sim.world;
      const x = c.x | 0, y = c.y | 0;
      const j = nav.step(f, x, y, sim.rand);
      if (j >= 0) {
        const nx = j % w.W;
        if (nx !== x) c.dir = nx > x ? 1 : -1;
        c.trail.unshift([x, y]); if (c.trail.length > 14) c.trail.pop();
        c.x = nx; c.y = (j / w.W) | 0; c.frame ^= 1;
        return true;
      }
      return false;
    }

    surfaceWalk(c, tx) {
      const w = this.sim.world, W = w.W;
      const x = c.x | 0, y = c.y | 0;
      let pick = -1, best = Math.abs(x - tx) + 0.5;
      for (let k = 0; k < 8; k++) {
        const nx = x + AS.NAV_DX[k], ny = y + AS.NAV_DY[k];
        if (!w.inb(nx, ny)) continue;
        const j = ny * W + nx;
        if (!AS.navWalkable(w, j)) continue;
        const s = Math.abs(nx - tx) + (P.solid[w.mat[j + W]] ? 0 : 0.5) + this.sim.rand.next() * 0.3;
        if (s < best) { best = s; pick = j; }
      }
      if (pick >= 0) {
        c.trail.unshift([x, y]); if (c.trail.length > 14) c.trail.pop();
        const nx = pick % W;
        if (nx !== x) c.dir = nx > x ? 1 : -1;
        c.x = nx; c.y = (pick / W) | 0; c.frame ^= 1;
        return true;
      }
      // fall / unstick
      if (w.inb(x, y + 1) && w.mat[(y + 1) * W + x] === M.AIR) c.y = y + 1;
      return false;
    }

    // Spiders hunt on the surface; centipedes and raiders also invade the nest.
    hunter(c, invades) {
      const sim = this.sim, w = sim.world, d = DEF[c.type], col = sim.colony, rng = sim.rand;
      const i = (c.y | 0) * w.W + (c.x | 0);
      if (w.mat[i] === M.WATER) { c.hp -= 0.05; if (w.mat[i - w.W] !== undefined && P.solid[w.mat[i - w.W]] === 0) c.y--; }
      if (P.solid[w.mat[i]]) { c.y = Math.max(0, c.y - 1); return; }
      if (!AS.navWalkable(w, i) && w.inb(c.x | 0, (c.y | 0) + 1) && !P.solid[w.mat[i + w.W]]) { c.y++; return; }
      if (c.cd > 0) c.cd--;
      this.antsBite(c);
      c.threat = this.nearNest(c, invades ? 90 : 60) || w.bg[i] === 1;
      const hurt = c.hp < c.maxHp * (c.type === 'raider' ? 0.5 : 0.35);
      if ((c.ate >= c.appetite || hurt || c.age > AS.DAY_TICKS * 0.7) && c.state !== 'leave') {
        c.state = 'leave';
        if (c.type !== 'raider') AS.story.event(sim, `The ${d.name.toLowerCase()} is leaving${c.ate ? ` after catching ${c.ate} ant${c.ate > 1 ? 's' : ''}` : ''}.`, { icon: c.type === 'spider' ? '🕷' : '🐛', x: c.x, y: c.y });
      }
      this.biteAnt(c, d);
      if (c.ignoreT > 0) c.ignoreT--;
      if (c.lurk > 0) { c.lurk--; if (c.lurk > 0 && !this.preyNear(c, invades, 10)) return; c.lurk = 0; }
      c.acc += d.speed * (c.state === 'chase' ? 1.25 : 1);
      if (c.acc < 1) return;
      c.acc -= 1;
      const inside = w.bg[i] === 1;
      if (c.state === 'leave') {
        // out of the nest first, then along the surface to the nearest edge of the world
        if (inside) { if (!this.stepNav(c, F.OUT)) this.surfaceWalk(c, c.x + c.dir * 5); }
        else if (!this.stepNav(c, c.x < w.W / 2 ? F.EDGE_L : F.EDGE_R)) this.surfaceWalk(c, c.x < w.W / 2 ? -5 : w.W + 5);
        if (c.x <= 3 || c.x >= w.W - 4) {
          c.alive = false;
          if (c.carry) col.stats.causes['brood stolen'] = (col.stats.causes['brood stolen'] || 0) + 1;
        }
        return;
      }
      // raiders grab brood and run
      if (c.type === 'raider' && col) {
        if (c.carry) { c.state = 'leave'; return; }
        const b = col.broodNear(c.x, c.y, 2);
        if (b) {
          col.broodAt.delete(b.cell); b.carried = true; c.carry = b; c.state = 'leave';
          AS.story && AS.story.event(sim, 'A raider snatched a piece of brood!', { kind: 'bad', x: c.x, y: c.y, icon: '⚔' });
          return;
        }
      }
      // chase ants it can see on the surface (giving up on ones it can't reach)
      const prey = this.preyNear(c, invades && inside ? false : true, 16);
      if (prey) {
        if (c.preyId !== prey.id) { c.preyId = prey.id; c.chaseBest = 1e9; c.chaseSteps = 0; }
        c.state = 'chase';
        this.chaseStep(c, prey.x, prey.y, invades);
        const dd = Math.abs(prey.x - c.x) + Math.abs(prey.y - c.y);
        if (dd < c.chaseBest - 0.5) { c.chaseBest = dd; c.chaseSteps = 0; } else if (++c.chaseSteps > 25) { c.ignoreId = prey.id; c.ignoreT = 400; c.preyId = 0; }
        return;
      }
      c.state = 'approach';
      if (invades && col) {
        // the brood field leads from the surface, in through an entrance, to the nursery
        if (this.stepNav(c, F.BROOD) || this.stepNav(c, F.QUEEN)) return;
        const e = this.nearestEntrance(c);
        if (e) { this.travel(c, e.x); return; }
      }
      // patrol around the nest, pausing to lie in ambush now and then
      const e = this.nearestEntrance(c);
      if (c.goal === undefined || Math.abs(c.goal - c.x) <= 3) {
        if (c.goal !== undefined && rng.chance(0.5)) c.lurk = rng.irange(120, 500);
        c.goal = AS.clamp(Math.round((e ? e.x : w.W / 2) + rng.range(-60, 60)), 6, w.W - 7);
      }
      this.travel(c, c.goal);
    }

    // nearest visible ant on the surface (skipping one it recently gave up on)
    preyNear(c, surfaceOnly, range) {
      const col = this.sim.colony, w = this.sim.world;
      if (!col) return null;
      let prey = null, pd = range;
      for (const a of col.ants) {
        if (!a.alive || (c.ignoreT > 0 && a.id === c.ignoreId)) continue;
        if (surfaceOnly && w.bg[a.y * w.W + a.x] !== 0) continue;
        const dd = Math.abs(a.x - c.x) + Math.abs(a.y - c.y);
        if (dd < pd) { pd = dd; prey = a; }
      }
      return prey;
    }

    // long walks use the edge flow fields; the last few cells are greedy
    travel(c, tx) {
      if (Math.abs(c.x - tx) <= 3) return this.surfaceWalk(c, tx);
      return this.stepNav(c, tx < c.x ? F.EDGE_L : F.EDGE_R) || this.surfaceWalk(c, tx);
    }

    // greedy step toward a point; surface hunters won't follow prey down into the nest
    chaseStep(c, tx, ty, mayEnter) {
      const w = this.sim.world, W = w.W;
      const x = c.x | 0, y = c.y | 0;
      let pick = -1, best = Math.hypot(tx - x, ty - y) + 0.4;
      for (let k = 0; k < 8; k++) {
        const nx = x + AS.NAV_DX[k], ny = y + AS.NAV_DY[k];
        if (!w.inb(nx, ny)) continue;
        const j = ny * W + nx;
        if (!AS.navWalkable(w, j) || (!mayEnter && w.bg[j] === 1)) continue;
        const s = Math.hypot(tx - nx, ty - ny) + this.sim.rand.next() * 0.3;
        if (s < best) { best = s; pick = j; }
      }
      if (pick < 0) return false;
      c.trail.unshift([x, y]); if (c.trail.length > 14) c.trail.pop();
      const nx = pick % W;
      if (nx !== x) c.dir = nx > x ? 1 : -1;
      c.x = nx; c.y = (pick / W) | 0; c.frame ^= 1;
      return true;
    }

    nearestEntrance(c) {
      let best = null, bd = 1e9;
      for (const e of this.sim.nest.entrances) { const d = Math.abs(e.x - c.x); if (d < bd) { bd = d; best = e; } }
      return best;
    }

    mole(c) {
      const sim = this.sim, w = sim.world, W = w.W, col = sim.colony, rng = sim.rand;
      c.threat = false;
      c.acc += DEF.mole.speed * (c.hp < c.maxHp * 0.5 ? 1.6 : 1);
      if (c.cd > 0) c.cd--;
      this.antsBite(c);
      if (c.hp < c.maxHp * 0.5 && c.state !== 'leave') { c.state = 'leave'; c.dir = -c.dir; AS.story.event(sim, 'The ants drove the mole away!', { kind: 'good', icon: '🦔', x: c.x, y: c.y, major: true }); }
      if (c.acc < 1) return;
      c.acc -= 1;
      // gently wavy path, steering around rocks
      const nx = c.fx + c.dir;
      let ny = c.fy + Math.sin((c.fx + c.wob * 30) * 0.05) * 0.35;
      const ahead = (Math.round(ny) * W + Math.round(nx + c.dir * 5));
      if (w.mat[ahead] === M.ROCK || w.mat[ahead] === M.BEDROCK) ny += (w.mat[ahead - W * 6] === M.ROCK ? 1 : -1) * 1.2;
      const minY = w.surf[AS.clamp(Math.round(nx), 0, W - 1)] + 9;
      ny = AS.clamp(ny, minY, w.H - 30);
      c.fx = nx; c.fy = ny; c.x = Math.round(nx); c.y = Math.round(ny);
      c.frame ^= 1;
      const R = 4;
      for (let dy = -R; dy <= R; dy++) for (let dx = -R - 1; dx <= R + 1; dx++) {
        if ((dx * dx) / 1.4 + dy * dy > R * R) continue;
        const x = c.x + dx, y = c.y + dy;
        if (!w.inb(x, y)) continue;
        const i = y * W + x, m = w.mat[i];
        if (P.soil[m] || m === M.LOOSE || m === M.FOOD || m === M.CORPSE || m === M.WASTE || m === M.ROOT) { w.set(i, M.AIR, 0); }
      }
      // molehill: push soil up to the surface now and then
      if (rng.chance(0.03)) {
        const x = c.x, top = w.groundAir(x);
        for (let k = 0; k < 14; k++) {
          const xx = x + rng.irange(-3, 3), yy = top - rng.irange(0, 2);
          if (w.inb(xx, yy) && w.mat[yy * W + xx] === M.AIR) w.set(yy * W + xx, M.LOOSE, M.TOPSOIL);
        }
      }
      // eat what it bumps into
      if (col) {
        for (const a of col.ants) {
          if (a.alive && Math.abs(a.x - c.x) <= R + 1 && Math.abs(a.y - c.y) <= R && rng.chance(0.25)) col.kill(a, 'eaten by a mole');
        }
        for (const b of col.brood) {
          if (b.alive && !b.carried && Math.abs(b.x - c.x) <= R + 1 && Math.abs(b.y - c.y) <= R) { b.alive = false; col.broodAt.delete(b.cell); col.stats.causes['brood: eaten by a mole'] = (col.stats.causes['brood: eaten by a mole'] || 0) + 1; }
        }
        c.threat = w.bg[c.y * W + c.x] === 1 && this.nearNest(c, 120);
      }
      if (c.x < -6 || c.x > W + 6) c.alive = false;
    }

    bird(c) {
      const sim = this.sim, w = sim.world, col = sim.colony;
      c.frame = ((sim.time.tick >> 3) & 1);
      if (c.state === 'approach') {
        c.fx += c.dir * 0.9;
        // spot an ant on the surface below
        if (col && c.ate < c.appetite && sim.rand.chance(0.04)) {
          for (const a of col.ants) {
            if (a.alive && w.bg[a.y * w.W + a.x] === 0 && Math.abs(a.x - c.fx) < 30 && a.caste !== 'queen') { c.state = 'dive'; c.target = a; break; }
          }
        }
      } else if (c.state === 'dive') {
        const a = c.target;
        if (!a || !a.alive || w.bg[a.y * w.W + a.x] !== 0) { c.state = 'climb'; }
        else {
          const dx = a.x - c.fx, dy = a.y - 3 - c.fy, dd = Math.hypot(dx, dy) || 1;
          c.fx += dx / dd * 1.4; c.fy += dy / dd * 1.4;
          if (dd < 2.5) { col.kill(a, 'eaten by a bird'); c.ate++; c.state = 'climb'; }
        }
      } else if (c.state === 'climb') {
        c.fx += c.dir * 0.9; c.fy -= 0.7;
        if (c.fy < 30) c.state = c.ate < c.appetite ? 'approach' : 'leave';
      } else {
        c.fx += c.dir * 1.1; c.fy -= 0.15;
      }
      c.x = c.fx; c.y = c.fy;
      if (c.fx < -20 || c.fx > w.W + 20 || c.fy < -10) c.alive = false;
    }

    worm(c) {
      const sim = this.sim, w = sim.world, W = w.W;
      c.acc += DEF.worm.speed;
      const i = (c.y | 0) * W + (c.x | 0);
      if (!P.solid[w.mat[i + W]] && w.mat[i + W] !== M.WATER && c.y < w.H - 1) { c.y++; return; }
      // dries out in the sun after the rain has gone
      if (sim.weather.rain < 0.05 && w.bg[i] === 0) c.hp -= sim.time.daylight * 0.01 + 0.002;
      this.antsBite(c);
      if (c.acc < 1) return;
      c.acc -= 1;
      if (sim.rand.chance(0.05)) c.dir = -c.dir;
      this.surfaceWalk(c, c.x + c.dir * 4);
    }

    // ---- drawing -----------------------------------------------------------------------------
    draw(r) {
      for (const c of this.list) {
        if (!c.alive || !r.inView(c.x, c.y, 14)) continue;
        const x = Math.round(c.x), y = Math.round(c.y);
        switch (c.type) {
          case 'spider': drawSpider(r, x, y, c); break;
          case 'centipede': drawCentipede(r, x, y, c); break;
          case 'mole': drawMole(r, x, y, c); break;
          case 'bird': drawBird(r, x, y, c); break;
          case 'worm': drawWorm(r, x, y, c); break;
          case 'raider': this.drawRaider(r, c); break;
        }
      }
    }

    drawRaider(r, c) {
      if (!this.raiderSprites) {
        const keys = Object.keys(AS.SPECIES).filter((k) => k !== this.sim.speciesKey);
        this.raiderSpecies = AS.SPECIES[keys[(this.sim.seed.charCodeAt(0) + keys.length) % keys.length]];
        this.raiderSprites = AS.buildAntSprites(this.raiderSpecies);
      }
      const fake = { x: Math.round(c.x), y: Math.round(c.y), dir: c.dir > 0 ? 0 : 8, frame: c.frame, caste: 'worker', callow: 0, carry: c.carry ? AS.CARRY.BROOD : 0, state: '', raider: true };
      AS.drawAnt(r, fake, { sprites: this.raiderSprites, sim: this.sim });
    }
  }

  const SP = { body: C('#3b2a1f'), dark: C('#24180f'), hi: C('#6a5039'), leg: C('#2b1e15'), eye: C('#c9b26a') };
  function drawSpider(r, x, y, c) {
    const f = c.frame, d = c.dir;
    // legs: 4 pairs, knees up
    for (let k = 0; k < 4; k++) {
      const off = (k - 1.5) * 1.3;
      const lift = ((k + f) & 1) ? -1 : 0;
      for (const s of [-1, 1]) {
        const kx = x + Math.round(off + s * 2.5), ky = y - 3 + lift;
        const fx = x + Math.round(off * 1.6 + s * 4.5), fy = y + 1;
        line(r, x + Math.round(off * 0.5), y - 1, kx, ky, SP.leg);
        line(r, kx, ky, fx, fy, SP.leg);
      }
    }
    // abdomen (behind) and cephalothorax
    blob(r, x - d * 2, y - 2, 2.4, 1.9, SP.body, SP.hi, SP.dark);
    blob(r, x + d * 1.5, y - 2, 1.5, 1.3, SP.dark, SP.body, SP.dark);
    r.plot(x + d * 3, y - 3, SP.eye);
  }
  const CE = { a: C('#a4521f'), b: C('#7d3a16'), leg: C('#c9894a'), head: C('#5a2810') };
  function drawCentipede(r, x, y, c) {
    const segs = [[x, y]].concat(c.trail.slice(0, 12));
    for (let k = segs.length - 1; k >= 0; k--) {
      const [sx, sy] = segs[k];
      r.plot(sx, sy, k % 2 ? CE.a : CE.b); r.plot(sx, sy - 1, CE.a);
      const lf = (k + c.frame) & 1;
      r.plot(sx - (lf ? 1 : 0), sy + 1, CE.leg); r.plot(sx + (lf ? 0 : 1), sy - 2, CE.leg);
    }
    r.plot(x + c.dir, y - 1, CE.head); r.plot(x + c.dir * 2, y - 2, CE.leg); r.plot(x + c.dir * 2, y, CE.leg);
  }
  const MO = { a: C('#3d3633'), b: C('#4f4643'), c: C('#2c2624'), nose: C('#e59a9a'), claw: C('#e6d6c4') };
  function drawMole(r, x, y, c) {
    blob(r, x, y, 6.5, 3.6, MO.a, MO.b, MO.c);
    const d = c.dir;
    r.plot(x + d * 7, y, MO.nose); r.plot(x + d * 7, y - 1, MO.nose); r.plot(x + d * 8, y, MO.nose);
    const f = c.frame;
    for (let k = 0; k < 3; k++) { r.plot(x + d * (5 + k), y + 2 + (f ? 1 : 0), MO.claw); r.plot(x + d * (4 + k), y + 3, MO.claw); }
    r.plot(x + d * 5, y - 2, MO.c);
  }
  const BI = { a: C('#3d3b45'), b: C('#5b5866'), beak: C('#e0a83a') };
  function drawBird(r, x, y, c) {
    const d = c.dir;
    for (let k = -2; k <= 2; k++) r.plot(x + k * d, y, BI.a);
    r.plot(x + 3 * d, y - 1, BI.a); r.plot(x + 4 * d, y - 1, BI.beak);
    r.plot(x - 3 * d, y + 1, BI.a);
    const up = c.frame ? -1 : 1;
    for (let k = 1; k <= 4; k++) { r.plot(x - 1 * d + (k > 2 ? -d : 0), y + up * k * 0.8 - (up > 0 ? 0 : 0), BI.b); }
    for (let k = 1; k <= 3; k++) r.plot(x + 1 * d, y + up * k * 0.8, BI.b);
  }
  const WO = { a: C('#cf857e'), b: C('#b96f69'), c: C('#e3a29b') };
  function drawWorm(r, x, y, c) {
    const segs = [[x, y]].concat(c.trail.slice(0, 7));
    segs.forEach(([sx, sy], k) => r.plot(sx, sy, k === 0 ? WO.c : k % 3 === 1 ? WO.b : WO.a));
    if (segs.length < 6) for (let k = 1; k < 6; k++) r.plot(x - c.dir * k, y, k % 2 ? WO.a : WO.b);
  }

  function line(r, x0, y0, x1, y1, col) {
    const n = Math.max(Math.abs(x1 - x0), Math.abs(y1 - y0), 1);
    for (let s = 0; s <= n; s++) r.plot(Math.round(x0 + (x1 - x0) * s / n), Math.round(y0 + (y1 - y0) * s / n), col);
  }
  function blob(r, cx, cy, rx, ry, base, hi, dark) {
    for (let y = Math.floor(-ry); y <= Math.ceil(ry); y++) {
      for (let x = Math.floor(-rx); x <= Math.ceil(rx); x++) {
        const d = (x / rx) ** 2 + (y / ry) ** 2;
        if (d > 1) continue;
        const col = (y < -ry * 0.35 && x < rx * 0.2) ? hi : d > 0.7 && y > 0 ? dark : base;
        r.plot(cx + x, cy + y, col);
      }
    }
  }

  AS.Creatures = Creatures;
})(window.AS);
