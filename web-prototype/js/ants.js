'use strict';
// Individual ants: movement, survival (drowning, burial, exposure) and task behaviours. Plus sprites.
(function (AS) {
  const M = AS.M, P = AS.MP, F = AS.F;
  const CARRY = AS.CARRY = { NONE: 0, DIRT: 1, FOOD: 2, BROOD: 3, TRASH: 4 };
  const R = { ARRIVED: 1, MOVED: 2, WAIT: 3, STUCK: 4, UNREACH: 5 };
  const DROWN = 1400;   // ticks underwater before drowning (~4 in-game hours)
  // materials diggers remove (stored food and refuse are left for nurses / cleaners)
  const DIGT = new Uint8Array(AS.MAT_COUNT);
  for (let m = 0; m < AS.MAT_COUNT; m++) DIGT[m] = P.solid[m] && P.dig[m] && m !== M.FOOD && m !== M.CORPSE && m !== M.WASTE ? 1 : 0;

  class Ant {
    constructor(id, caste, x, y, colony) {
      const sp = colony.species, rng = colony.sim.rand;
      this.id = id; this.caste = caste;
      this.x = x; this.y = y;
      this.hx = rng.sign(); this.hy = 0; this.dir = this.hx > 0 ? 0 : 8;
      this.age = 0;
      const ls = sp.lifespan;
      this.life = rng.range(ls[0], ls[1]) * (caste === 'queen' ? 40 : caste === 'soldier' ? 1.25 : caste === 'male' ? 0.4 : 1);
      this.maxHp = caste === 'queen' ? 30 : caste === 'soldier' ? 6 : 2.2;
      this.maxHp *= sp.strength;
      this.hp = this.maxHp;
      const base = caste === 'queen' ? 0.06 : caste === 'soldier' ? 0.16 : 0.2;
      this.speed = base * sp.speed * (0.9 + rng.next() * 0.2);
      this.task = caste === 'queen' ? 'queen' : 'rest';
      this.state = '';
      this.carry = 0; this.carryMat = 0; this.carrySub = 0; this.carryMoist = 0; this.carryRef = null;
      this.moveAcc = rng.next();
      this.timer = 0; this.digT = 0;
      this.drown = 0; this.buried = 0;
      this.memX = -1; this.memY = 0; this.trail = 0;
      this.wdir = rng.sign();
      this.frame = 0;
      this.callow = 0;
      this.alive = true;
      this.outT = 0;
      this.dumpX = -1;
      this.target = -1;
      this.stuck = 0;
      this.canStep = false;
      this.fx = x; this.fy = y;
      this.portions = 0;
      this.badT = -1; this.tBest = 1e9; this.tSteps = 0;
    }
    get label() {
      const c = { worker: 'Worker', soldier: 'Soldier', queen: 'Queen', male: 'Male (winged)', princess: 'Princess (winged)' }[this.caste];
      return c;
    }
  }
  AS.Ant = Ant;

  // ---------------------------------------------------------------------------------------
  AS.antUpdate = function (a, col, sim) {
    const w = sim.world, W = w.W, mat = w.mat;
    const dtDay = 1 / AS.DAY_TICKS;
    a.age += dtDay;
    if (a.callow > 0) a.callow -= dtDay;
    if (a.age > a.life) { col.kill(a, 'old age'); return; }
    if (a.task === 'flight' && a.state === 'fly') { fly(a, col, sim); return; }

    const i = a.y * W + a.x;
    const m = mat[i];
    // --- water ---
    if (m === M.WATER) {
      const raft = sim.species.rafting || col.has('rafting');
      a.drown += raft ? 0.33 : 1;
      if (a.drown > DROWN * (a.caste === 'queen' ? 2 : 1)) { col.kill(a, 'drowned'); return; }
      if (((sim.time.tick + a.id) % 4) === 0) swim(a, w, sim.rand);
      return;
    } else if (a.drown > 0) a.drown = Math.max(0, a.drown - 0.5);
    // --- buried by sand or a cave-in ---
    if (P.solid[m]) {
      if (!escape(a, w, sim.rand)) {
        a.buried++;
        if (a.buried > 700) { col.kill(a, 'crushed in a cave-in'); return; }
        return;
      }
    } else if (a.buried > 0) a.buried = 0;
    // --- gravity ---
    if (!AS.navWalkable(w, i) && a.y < w.H - 1) {
      const b = i + W;
      if (mat[b] === M.AIR || mat[b] === M.WATER) { a.y++; return; }
    }
    // --- sealed in a pocket (e.g. inside a spoil mound or behind a cave-in)? dig out ---
    if (((sim.time.tick + a.id) % 30) === 0 && a.caste !== 'queen') {
      const nav = sim.nav;
      if (nav.srcCount[F.NEST] > 0 && nav.srcCount[F.OUT] > 0 &&
        nav.fields[F.NEST][i] >= 65534 && nav.fields[F.OUT][i] >= 65534) {
        a.lost = (a.lost || 0) + 30;
        if (a.lost > 600) { digOut(a, sim); a.lost = 450; }
      } else a.lost = 0;
    }
    // --- weather exposure on the surface ---
    if (w.bg[i] === 0 && ((sim.time.tick + a.id) % 60) === 0) {
      const T = sim.weather.temp;
      if (T < 0 || T > 46) {
        a.hp -= (T < 0 ? -T * 0.05 + 0.1 : (T - 46) * 0.1 + 0.1) * (1.2 - sim.species.coldTol * 0.5);
        if (a.hp <= 0) { col.kill(a, T < 0 ? 'froze' : 'heatstroke'); return; }
      }
    }
    if (a.hp < a.maxHp && ((sim.time.tick + a.id) & 127) === 0) a.hp = Math.min(a.maxHp, a.hp + 0.05);

    let spd = a.speed * (a.carry ? 0.8 : 1);
    if ((a.task === 'forage' || a.task === 'scout') && col.has('trails')) spd *= 1.15;
    a.moveAcc += spd;
    a.canStep = a.moveAcc >= 1;
    if (a.canStep) a.moveAcc -= 1;

    switch (a.task) {
      case 'dig': dig(a, col, sim); break;
      case 'forage': forage(a, col, sim, false); break;
      case 'scout': forage(a, col, sim, true); break;
      case 'nurse': nurse(a, col, sim); break;
      case 'trash': midden(a, col, sim); break;
      case 'defend': defend(a, col, sim); break;
      case 'queen': queen(a, col, sim); break;
      case 'flight': flight(a, col, sim); break;
      default: rest(a, col, sim);
    }
  };

  // ---- movement primitives ----------------------------------------------------------------
  function moveTo(a, j, W) {
    const nx = j % W, ny = (j / W) | 0;
    const dx = nx - a.x, dy = ny - a.y;
    a.hx = a.hx * 0.55 + dx * 0.45;
    a.hy = a.hy * 0.55 + dy * 0.45;
    a.x = nx; a.y = ny;
    a.frame ^= 1;
    a.dir = (Math.round(Math.atan2(a.hy, a.hx) / (Math.PI / 8)) + 16) & 15;
  }

  function goField(a, f, sim) {
    const nav = sim.nav, w = sim.world;
    const d = nav.fields[f][a.y * w.W + a.x];
    if (d === 0) return R.ARRIVED;
    if (!a.canStep) return R.WAIT;
    if (d >= 65534) { wander(a, w, sim.rand); return R.UNREACH; }
    const j = nav.step(f, a.x, a.y, sim.rand);
    if (j < 0) { a.stuck++; wander(a, w, sim.rand); return R.STUCK; }
    a.stuck = 0;
    moveTo(a, j, w.W);
    return R.MOVED;
  }

  function wander(a, w, rng, keepDir) {
    const W = w.W;
    const i = a.y * W + a.x;
    let pick = -1, bestS = -1e9;
    for (let k = 0; k < 8; k++) {
      const nx = a.x + AS.NAV_DX[k], ny = a.y + AS.NAV_DY[k];
      if (!w.inb(nx, ny)) continue;
      const j = i + AS.NAV_DY[k] * W + AS.NAV_DX[k];
      if (!AS.navWalkable(w, j)) continue;
      let s = rng.next() + (AS.NAV_DX[k] * a.hx + AS.NAV_DY[k] * a.hy) * (keepDir ? 1.2 : 0.4);
      if (s > bestS) { bestS = s; pick = j; }
    }
    if (pick >= 0) moveTo(a, pick, W);
  }

  // Greedy walk across the surface toward tx (climbs over bumps)
  function walkTo(a, tx, w, rng) {
    if (!a.canStep) return;
    const W = w.W, i = a.y * W + a.x;
    let pick = -1, bestS = Math.abs(a.x - tx) + 0.6;
    for (let k = 0; k < 8; k++) {
      const nx = a.x + AS.NAV_DX[k], ny = a.y + AS.NAV_DY[k];
      if (!w.inb(nx, ny)) continue;
      const j = i + AS.NAV_DY[k] * W + AS.NAV_DX[k];
      if (!AS.navWalkable(w, j)) continue;
      const ground = P.solid[w.mat[j + W]] ? 0 : 0.45;
      const back = (nx - a.x) * a.hx < 0 ? 0.25 : 0;
      // don't drop back down a hole / nest entrance while walking on the surface
      const hole = w.bg[j] === 1 && w.bg[i] === 0 ? 1.5 : 0;
      const s = Math.abs(nx - tx) + ground + back + hole + rng.next() * 0.3;
      if (s < bestS) { bestS = s; pick = j; }
    }
    if (pick >= 0) { moveTo(a, pick, W); a.stuck = 0; }
    else { a.stuck++; wander(a, w, rng); }
  }

  // Long walks across the surface follow the "toward the left/right edge" flow fields, which know
  // how to climb mounds, skirt holes and get round rocks. Only the last few cells are greedy.
  function travelX(a, tx, sim) {
    if (Math.abs(a.x - tx) <= 3) { walkTo(a, tx, sim.world, sim.rand); return R.MOVED; }
    return goField(a, tx < a.x ? F.EDGE_L : F.EDGE_R, sim);
  }
  AS.travelField = (x, tx) => (tx < x ? F.EDGE_L : F.EDGE_R);

  function swim(a, w, rng) {
    const W = w.W, i = a.y * W + a.x;
    // float upward / toward air
    const opts = [[0, -1], [-1, -1], [1, -1], [-1, 0], [1, 0]];
    for (const [dx, dy] of opts) {
      if (rng.chance(0.3)) continue;
      const nx = a.x + dx, ny = a.y + dy;
      if (!w.inb(nx, ny)) continue;
      const j = i + dy * W + dx;
      const m = w.mat[j];
      if (m === M.AIR || m === M.WATER) { moveTo(a, j, W); return; }
    }
  }

  function escape(a, w, rng) {
    const W = w.W, i = a.y * W + a.x;
    const order = [[0, -1], [-1, -1], [1, -1], [-1, 0], [1, 0], [-1, 1], [1, 1], [0, 1]];
    for (const [dx, dy] of order) {
      const nx = a.x + dx, ny = a.y + dy;
      if (!w.inb(nx, ny)) continue;
      if (w.mat[i + dy * W + dx] === M.AIR) { a.x = nx; a.y = ny; return true; }
    }
    // dig upward through loose material
    if (rng.chance(0.02) && a.y > 0) {
      const j = i - W, m = w.mat[j];
      if (P.granular[m]) { w.set(j, M.AIR, 0); a.y--; return true; }
    }
    return false;
  }

  function outside(a, w) { return w.bg[a.y * w.W + a.x] === 0; }

  // chew through one cell of soil toward the nearest entrance (or upward)
  function digOut(a, sim) {
    const w = sim.world, W = w.W;
    const e = nearestEntrance(a, sim);
    const sx = e ? Math.sign(e.x - a.x) : 0;
    const order = [[sx, -1], [0, -1], [sx, 0], [-sx, -1], [-sx, 0], [sx || 1, 1]];
    for (const [dx, dy] of order) {
      const x = a.x + dx, y = a.y + dy;
      if (!w.inb(x, y)) continue;
      const j = y * W + x, m = w.mat[j];
      if (P.solid[m] && P.dig[m] && m !== M.ROCK) {
        w.set(j, M.AIR, 0);
        a.x = x; a.y = y;
        return;
      }
    }
  }

  function nearestEntrance(a, sim) {
    let best = null, bd = 1e9;
    for (const e of sim.nest.entrances) { const d = Math.abs(e.x - a.x); if (d < bd) { bd = d; best = e; } }
    return best;
  }

  function dropCarried(a, sim, asMat) {
    // put whatever we carry into the world at (or next to) our cell
    const w = sim.world, W = w.W;
    const cands = [[0, 0], [0, -1], [-1, 0], [1, 0], [-1, -1], [1, -1]];
    for (const [dx, dy] of cands) {
      const x = a.x + dx, y = a.y + dy;
      if (!w.inb(x, y)) continue;
      const i = y * W + x;
      if (w.mat[i] !== M.AIR) continue;
      w.set(i, asMat, a.carrySub);
      if (asMat === M.LOOSE) w.moist[i] = a.carryMoist;
      a.carry = 0; a.carryRef = null;
      return true;
    }
    return false;
  }

  // ---- behaviours --------------------------------------------------------------------------
  function deliverFood(a, col, sim) {
    const w = sim.world;
    const r = goField(a, F.FOOD, sim);
    if (outside(a, w)) layTrail(a, sim);
    if (r === R.ARRIVED) {
      // walk a few steps into the granary so the doorway doesn't get blocked by the pile
      if (a.dropWalk === undefined || a.dropWalk < 0) a.dropWalk = sim.rand.irange(2, 9);
      if (a.dropWalk > 0) {
        if (a.canStep) { a.dropWalk--; wanderInChamber(a, sim); }
        return;
      }
      if (dropCarried(a, sim, M.FOOD)) {
        col.stats.foodIn++;
        a.state = ''; a.dropWalk = -1;
      } else if (a.canStep) wander(a, w, sim.rand);
    } else if (r === R.UNREACH && outside(a, w)) {
      const e = nearestEntrance(a, sim);
      if (e) travelX(a, e.x, sim);
    }
  }

  // one step to a random walkable cell inside the chamber we're standing in, preferring the far side
  function wanderInChamber(a, sim) {
    const w = sim.world, W = w.W, nest = sim.nest;
    const here = nest.chamberMap[a.y * W + a.x];
    let pick = -1, best = -1e9;
    for (let k = 0; k < 8; k++) {
      const nx = a.x + AS.NAV_DX[k], ny = a.y + AS.NAV_DY[k];
      if (!w.inb(nx, ny)) continue;
      const j = ny * W + nx;
      if (!AS.navWalkable(w, j) || (here && nest.chamberMap[j] !== here)) continue;
      const s = sim.rand.next() + AS.NAV_DX[k] * a.hx * 0.6 + AS.NAV_DY[k] * 0.3;
      if (s > best) { best = s; pick = j; }
    }
    if (pick >= 0) moveTo(a, pick, W);
  }

  function layTrail(a, sim) {
    const w = sim.world, i = a.y * w.W + a.x;
    if (a.trail > 0.02) {
      if (w.pher[i] < a.trail) w.pher[i] = a.trail;
      if (a.canStep) a.trail *= 0.992;
    }
  }

  function deliverTrash(a, col, sim) {
    const r = goField(a, F.MIDDEN, sim);
    if (r === R.ARRIVED || (r === R.UNREACH && a.stuck > 40)) dropCarried(a, sim, a.carryMat);
  }

  function handleCarry(a, col, sim) {
    if (a.carry === CARRY.FOOD) { deliverFood(a, col, sim); return true; }
    if (a.carry === CARRY.TRASH) { deliverTrash(a, col, sim); return true; }
    if (a.carry === CARRY.DIRT) { dumpDirt(a, col, sim); return true; }
    if (a.carry === CARRY.BROOD) { carryBrood(a, col, sim); return true; }
    return false;
  }

  function dig(a, col, sim) {
    if (a.carry) { handleCarry(a, col, sim); return; }
    const w = sim.world, W = w.W, nav = sim.nav;
    const i = a.y * W + a.x;
    const d = nav.fields[F.DIG][i];
    if (d <= 1) {
      // find an adjacent planned cell to work on
      let t = a.target;
      if (t < 0 || !(w.flags[t] & AS.FLAG.PLAN) || !DIGT[w.mat[t]] || Math.abs((t % W) - a.x) > 1 || Math.abs(((t / W) | 0) - a.y) > 1) {
        t = -1;
        const start = sim.rand.int(8);
        for (let kk = 0; kk < 8; kk++) {
          const k = (kk + start) & 7;
          const j = i + AS.NAV_DY[k] * W + AS.NAV_DX[k];
          if (j < 0 || j >= w.N) continue;
          if ((w.flags[j] & AS.FLAG.PLAN) && DIGT[w.mat[j]]) { t = j; break; }
        }
        a.target = t; a.digT = 0;
      }
      if (t >= 0) {
        const m = w.mat[t];
        const mo = w.moist[t];
        const wetF = P.moistHold[m] ? (mo > 40 && mo < 200 ? 0.7 : mo >= 225 ? 1.3 : 1) : 1;
        const need = P.dig[m] * wetF / sim.species.dig / (a.caste === 'queen' ? 0.6 : a.caste === 'soldier' ? 1.3 : 1);
        a.digT += 1;
        // face the work
        a.hx = (t % W) - a.x; a.hy = ((t / W) | 0) - a.y;
        a.dir = (Math.round(Math.atan2(a.hy, a.hx) / (Math.PI / 8)) + 16) & 15;
        if ((a.digT & 7) === 0) a.frame ^= 1;
        if (a.digT >= need) excavate(a, t, sim);
        return;
      }
    }
    const r = goField(a, F.DIG, sim);
    if (r === R.MOVED) a.timer = 0;
    else if (r === R.UNREACH && a.caste !== 'queen') { a.timer++; if (a.timer > 300) { a.task = 'rest'; a.timer = 0; } }
  }

  function excavate(a, t, sim) {
    const w = sim.world, m = w.mat[t];
    a.digT = 0; a.target = -1;
    if (m === M.FOOD) { a.carry = CARRY.FOOD; a.carrySub = w.sub[t]; }
    else if (m === M.CORPSE || m === M.WASTE) { a.carry = CARRY.TRASH; a.carryMat = m; a.carrySub = w.sub[t]; }
    else {
      a.carry = CARRY.DIRT;
      if (m === M.LOOSE) { a.carryMat = M.LOOSE; a.carrySub = w.sub[t]; }
      else if (P.soil[m]) { a.carryMat = M.LOOSE; a.carrySub = m; }
      else { a.carryMat = m; a.carrySub = w.sub[t]; }
      a.carryMoist = w.moist[t];
    }
    w.set(t, M.AIR, 0);
    w.moist[t] = 0;
    // freshly dug walls get packed if the colony knows how
    if (sim.colony.has('walls')) {
      for (let k = 0; k < 8; k++) {
        const j = t + AS.NAV_DY[k] * w.W + AS.NAV_DX[k];
        if (P.soil[w.mat[j]]) w.flags[j] |= AS.FLAG.REINF;
      }
    }
  }

  // on the surface, or standing in the mouth of an entrance
  function nearOutside(a, sim, d) {
    const w = sim.world, i = a.y * w.W + a.x;
    return w.bg[i] === 0 || sim.nav.fields[F.OUT][i] <= d;
  }

  function dumpDirt(a, col, sim) {
    const w = sim.world;
    const r = goField(a, F.DUMP, sim);
    const d = sim.nav.fields[F.DUMP][a.y * w.W + a.x];
    if (r === R.ARRIVED || (d <= 3 && outside(a, w) && sim.rand.chance(0.04))) {
      if (dropCarried(a, sim, a.carryMat)) { a.stuck = 0; return; }
    }
    if (r === R.MOVED) a.timer = 0;
    else if (r === R.UNREACH || a.stuck > 80) {
      // can't get out for a long while (plugged / flooded): stash it in the midden
      a.timer++;
      if (a.timer > 150) {
        const r2 = goField(a, F.MIDDEN, sim);
        if (r2 === R.ARRIVED || a.timer > 600) { dropCarried(a, sim, a.carryMat); a.stuck = 0; a.timer = 0; }
      }
    }
  }

  function scanFood(a, w, r) {
    const W = w.W;
    let best = -1, bd = 1e9;
    for (let dy = -r; dy <= r; dy++) {
      const y = a.y + dy;
      if (y < 0 || y >= w.H) continue;
      for (let dx = -r; dx <= r; dx++) {
        const x = a.x + dx;
        if (x < 0 || x >= W) continue;
        const i = y * W + x;
        if (w.mat[i] === M.FOOD && w.bg[i] === 0 && i !== a.badT && (AS.navWalkable(w, i - 1) || AS.navWalkable(w, i + 1) || AS.navWalkable(w, i - W) || AS.navWalkable(w, i - W - 1) || AS.navWalkable(w, i - W + 1))) {
          const d = dx * dx + dy * dy;
          if (d < bd) { bd = d; best = i; }
        }
      }
    }
    return best;
  }

  function forage(a, col, sim, scout) {
    if (a.carry) { handleCarry(a, col, sim); return; }
    const w = sim.world, W = w.W, rng = sim.rand;
    if (!outside(a, w) && !(a.outT > 0 && nearOutside(a, sim, 5))) {
      a.outT = 0;
      a.trailDir = 0;
      if (!col.canForage) { rest(a, col, sim); return; }
      if (a.memX < 0 && !scout && col.foodSpots.length && rng.chance(0.5)) {
        const s = col.foodSpots[rng.int(col.foodSpots.length)];
        a.memX = s.x; a.memY = s.y;
      }
      goField(a, F.OUT, sim);
      return;
    }
    a.outT++;
    const maxOut = AS.DAY_TICKS * (scout ? 0.35 : 0.22);
    if (!col.canForage || a.outT > maxOut) {
      const r = goField(a, F.NEST, sim);
      if (r === R.UNREACH) { const e = nearestEntrance(a, sim); if (e) travelX(a, e.x, sim); }
      return;
    }
    // chasing a seen food item
    if (a.target >= 0) {
      if (w.mat[a.target] !== M.FOOD) a.target = -1;
      else {
        const tx = a.target % W, ty = (a.target / W) | 0;
        if (Math.abs(tx - a.x) <= 1 && Math.abs(ty - a.y) <= 1) { pickFood(a, a.target, col, sim); return; }
        if (!a.canStep) return;
        // step toward it
        stepToward(a, tx, ty, w, rng);
        const dd = Math.hypot(tx - a.x, ty - a.y);
        if (dd < a.tBest - 0.5) { a.tBest = dd; a.tSteps = 0; } else a.tSteps++;
        if (a.stuck > 25 || a.tSteps > 30) { a.badT = a.target; a.target = -1; a.stuck = 0; }
        return;
      }
    }
    if (a.canStep && ((sim.time.tick + a.id) & 3) === 0) {
      const f = scanFood(a, w, scout ? 7 : 6);
      if (f >= 0) { a.target = f; a.tBest = 1e9; a.tSteps = 0; return; }
    }
    // live prey: earthworms on the surface get swarmed and killed
    const prey = huntTarget(a, sim);
    if (prey) {
      if (Math.abs(prey.x - a.x) + Math.abs(prey.y - a.y) <= 2) {
        // biting (damage is applied by the prey's own update); face it and wiggle
        a.hx = Math.sign(prey.x - a.x) || a.hx; a.dir = a.hx > 0 ? 0 : 8;
        if ((sim.time.tick & 3) === 0) a.frame ^= 1;
        return;
      }
      if (a.canStep) stepToward(a, Math.round(prey.x), Math.round(prey.y), w, rng);
      return;
    }
    if (!a.canStep) return;
    const e = nearestEntrance(a, sim);
    const ex = e ? e.x : a.x;
    if (!scout && a.memX >= 0) {
      travelX(a, a.memX, sim);
      if (Math.abs(a.x - a.memX) <= 2 || a.stuck > 40) { a.memX = -1; a.stuck = 0; }
      return;
    }
    if (!scout && followTrail(a, w, rng, ex)) return;
    // explore with persistence, within the colony's range
    const range = scout ? w.W * 0.45 : 60 + Math.min(260, col.population * 0.35);
    if (Math.abs(a.x - ex) > range) a.wdir = a.x > ex ? -1 : 1;
    else if (rng.chance(0.012)) a.wdir = -a.wdir;
    if (a.x <= 4) a.wdir = 1; else if (a.x >= w.W - 5) a.wdir = -1;
    const r = goField(a, a.wdir < 0 ? F.EDGE_L : F.EDGE_R, sim);
    if (r === R.ARRIVED || r === R.UNREACH || a.stuck > 20) { a.wdir = -a.wdir; a.stuck = 0; }
  }

  // a worm (or other small live prey) within sight on the surface
  function huntTarget(a, sim) {
    const cr = sim.creatures;
    if (!cr || !cr.list.length) return null;
    let best = null, bd = 12;
    for (const c of cr.list) {
      if (!c.alive || c.type !== 'worm') continue;
      const d = Math.abs(c.x - a.x) + Math.abs(c.y - a.y);
      if (d < bd) { bd = d; best = c; }
    }
    return best;
  }

  function stepToward(a, tx, ty, w, rng) {
    const W = w.W, i = a.y * W + a.x;
    let pick = -1, bestS = Math.hypot(tx - a.x, ty - a.y) + 0.5;
    for (let k = 0; k < 8; k++) {
      const nx = a.x + AS.NAV_DX[k], ny = a.y + AS.NAV_DY[k];
      if (!w.inb(nx, ny)) continue;
      const j = i + AS.NAV_DY[k] * W + AS.NAV_DX[k];
      if (!AS.navWalkable(w, j)) continue;
      const s = Math.hypot(tx - nx, ty - ny) + rng.next() * 0.3;
      if (s < bestS) { bestS = s; pick = j; }
    }
    if (pick >= 0) { moveTo(a, pick, W); a.stuck = 0; } else { a.stuck++; wander(a, w, rng); }
  }

  function followTrail(a, w, rng, ex) {
    const W = w.W, i = a.y * W + a.x;
    const here = w.pher[i];
    let pick = -1, best = Math.max(0.04, here * 0.9);
    // outbound ants only follow the trail away from home (never back toward the nest),
    // so a gap in the trail can't trap them in a back-and-forth loop
    const away = a.trailDir || (a.x >= ex ? 1 : -1);
    for (let k = 0; k < 8; k++) {
      if (AS.NAV_DX[k] === -away) continue;
      const nx = a.x + AS.NAV_DX[k], ny = a.y + AS.NAV_DY[k];
      if (!w.inb(nx, ny)) continue;
      const j = i + AS.NAV_DY[k] * W + AS.NAV_DX[k];
      if (!AS.navWalkable(w, j)) continue;
      const v = w.pher[j] * (AS.NAV_DX[k] === away ? 1.05 : 1) + rng.next() * 0.01;
      if (v > best) { best = v; pick = j; }
    }
    if (pick >= 0) { a.trailDir = away; a.wdir = away; moveTo(a, pick, W); return true; }
    return false;
  }

  function pickFood(a, j, col, sim) {
    const w = sim.world, W = w.W;
    const x = j % W, y = (j / W) | 0;
    a.carry = CARRY.FOOD;
    a.carrySub = w.sub[j];
    w.set(j, M.AIR, 0);
    a.target = -1;
    a.trail = 1;
    // more food nearby? remember it and recruit nest-mates
    let more = 0;
    for (let dy = -5; dy <= 5; dy++) for (let dx = -5; dx <= 5; dx++) {
      if (w.inb(x + dx, y + dy) && w.mat[(y + dy) * W + x + dx] === M.FOOD) more++;
    }
    if (more > 0) {
      a.memX = x; a.memY = y;
      const fresh = !col.foodSpots.some((f) => Math.abs(f.x - x) < 8);
      col.addSpot(x, y);
      if (more > 6) col.addSpot(x, y);
      if (fresh && more >= 8) {
        const who = a.task === 'scout' ? 'A scout' : 'A forager';
        AS.story.event(sim, `${who} found a food bonanza (${more + 1} pieces) and is recruiting nest-mates!`, { kind: 'good', icon: '🍖', x, y, label: 'food!' });
      }
    } else a.memX = -1;
  }

  function carryBrood(a, col, sim) {
    const r = goField(a, F.BROOD, sim);
    const b = a.carryRef;
    if (!b || !b.alive) { a.carry = 0; a.carryRef = null; return; }
    b.x = a.x; b.y = a.y;
    const ch = sim.nest.chamberAt(a.x, a.y);
    if (r === R.ARRIVED || (ch && ch.type === 'brood') || (r === R.UNREACH && a.stuck > 30)) {
      col.placeBrood(b, a.x, a.y, ch && ch.type === 'brood' ? ch : null);
      a.carry = 0; a.carryRef = null;
    }
  }

  function nurse(a, col, sim) {
    const w = sim.world, W = w.W, rng = sim.rand;
    if (a.carry === CARRY.FOOD && a.state === 'feed') {
      // one item is chewed up and shared between several larvae
      const r = goField(a, F.BROOD, sim);
      const d = sim.nav.fields[F.BROOD][a.y * W + a.x];
      if (r === R.ARRIVED || d <= 3 || (r === R.UNREACH && a.stuck > 30)) {
        a.digT++;
        if (a.digT < 12) return;   // a short pause per feeding
        a.digT = 0;
        let best = null, bd = 1e9;
        for (const b of col.brood) {
          if (!b.alive || b.carried || b.stage !== AS.BROOD_STAGE.LARVA || !b.hungry) continue;
          const dd = Math.abs(b.x - a.x) + Math.abs(b.y - a.y);
          if (dd < bd) { bd = dd; best = b; }
        }
        if (best && bd < 40) { best.meals++; best.hungry = false; a.portions--; }
        else { col.foodDebt = Math.max(0, col.foodDebt - a.portions); a.portions = 0; }   // the rest goes to the queen / nest-mates
        if (a.portions <= 0) { a.carry = 0; a.state = ''; }
      }
      return;
    }
    if (a.carry) { handleCarry(a, col, sim); return; }
    // 1. move misplaced brood
    if (col.pickupWork.length && (a.id % 3 === 0 || col.hungryLarvae === 0)) {
      const r = goField(a, F.PICKUP, sim);
      if (r === R.ARRIVED) {
        const b = col.broodNear(a.x, a.y, 2);
        if (b && b.misplaced) { col.pickBrood(b, a); return; }
      }
      if (r !== R.UNREACH) return;
    }
    // 2. feed hungry larvae
    if (col.hungryLarvae > 0 && col.foodCells.length) {
      // walk to an actual stored food item (the GRAIN field leads right next to one)
      const r = goField(a, F.GRAIN, sim);
      if (r === R.ARRIVED) {
        for (let k = 0; k < 8; k++) {
          const j = a.y * W + a.x + AS.NAV_DY[k] * W + AS.NAV_DX[k];
          if (w.mat[j] === M.FOOD && sim.nest.chamberMap[j]) {
            a.carry = CARRY.FOOD; a.carrySub = w.sub[j]; a.state = 'feed';
            a.portions = Math.max(2, Math.round((AS.FOOD_VALUE[w.sub[j]] || 2) * 1.5));
            w.set(j, M.AIR, 0);
            return;
          }
        }
      }
      if (r !== R.UNREACH) return;
    }
    // 3. tend the brood pile: settle beside it and groom, don't pace about
    settle(a, F.BROOD, sim, 0.02);
  }

  // Walk to a field's goal, then mostly stay put (with the odd stretch and antenna twitch).
  function settle(a, f, sim, stroll) {
    const d = sim.nav.fields[f][a.y * sim.world.W + a.x];
    if (d <= 2) {
      a.idleT = (a.idleT || 0) + 1;
      if (a.canStep && sim.rand.chance(stroll)) wanderInChamber(a, sim);
      else if ((a.idleT % 40) === 0) a.frame ^= 1;
      return R.ARRIVED;
    }
    a.idleT = 0;
    return goField(a, f, sim);
  }

  function midden(a, col, sim) {
    if (a.carry) { handleCarry(a, col, sim); return; }
    const w = sim.world, W = w.W;
    const r = goField(a, F.TRASH, sim);
    if (r === R.ARRIVED) {
      for (let dy = -1; dy <= 1; dy++) for (let dx = -1; dx <= 1; dx++) {
        const x = a.x + dx, y = a.y + dy;
        if (!w.inb(x, y)) continue;
        const i = y * W + x, m = w.mat[i];
        if (m === M.CORPSE || m === M.WASTE) {
          const ch = sim.nest.chamberAt(x, y);
          if (ch && ch.type === 'midden') continue;
          a.carry = CARRY.TRASH; a.carryMat = m; a.carrySub = w.sub[i];
          w.set(i, M.AIR, 0);
          return;
        }
        if (m === M.FOOD && w.bg[i] === 1 && !sim.nest.chamberMap[i]) {
          a.carry = CARRY.FOOD; a.carrySub = w.sub[i];
          w.set(i, M.AIR, 0);
          return;
        }
      }
      if (a.canStep) wander(a, w, sim.rand);
    } else if (r === R.UNREACH) { a.timer++; if (a.timer > 200) { a.task = 'rest'; a.timer = 0; } }
  }

  function defend(a, col, sim) {
    if (a.carry) { handleCarry(a, col, sim); return; }
    const cr = sim.creatures;
    const c = cr ? cr.nearest(a.x, a.y, 3) : null;
    if (c) {
      const dmg = (a.caste === 'soldier' ? 0.11 : 0.03) * sim.species.strength * (0.6 + sim.species.aggression * 0.6);
      c.hp -= dmg;
      c.antDmg = (c.antDmg || 0) + dmg;
      a.hx = Math.sign(c.x - a.x) || a.hx; a.hy = 0;
      a.dir = a.hx > 0 ? 0 : 8;
      if ((sim.time.tick & 3) === 0) a.frame ^= 1;
      return;
    }
    const r = goField(a, F.THREAT, sim);
    if (r === R.UNREACH) { a.timer++; if (a.timer > 120) { a.task = 'rest'; a.timer = 0; } }
  }

  function rest(a, col, sim) {
    if (a.carry) { handleCarry(a, col, sim); return; }
    settle(a, F.NEST, sim, 0.01);
  }

  function queen(a, col, sim) {
    if (a.carry) { handleCarry(a, col, sim); return; }
    const w = sim.world;
    const qc = sim.nest.ofType('queen')[0];
    const here = sim.nest.chamberAt(a.x, a.y);
    if (qc && here !== qc && qc.cells.some((i) => AS.navWalkable(w, i))) {
      // walk back to the royal chamber (uses the nest field as a rough guide)
      goField(a, F.NEST, sim);
      return;
    }
    a.idleT = (a.idleT || 0) + 1;
    if (a.canStep && sim.rand.chance(0.006)) wanderInChamber(a, sim);
    else if ((a.idleT % 60) === 0) a.frame ^= 1;
  }

  function flight(a, col, sim) {
    const w = sim.world;
    if (a.state === 'fly') return;
    if (!outside(a, w)) { goField(a, F.OUT, sim); return; }
    // climb a little then take off
    a.timer++;
    if (a.timer > 40) { a.state = 'fly'; a.fx = a.x; a.fy = a.y; }
    else if (a.canStep) wander(a, w, sim.rand);
  }

  function fly(a, col, sim) {
    const wind = sim.weather.wind * sim.weather.windDir;
    a.fy -= 0.35 + sim.rand.next() * 0.25;
    a.fx += wind * 0.5 + Math.sin((sim.time.tick + a.id * 13) * 0.15) * 0.5;
    a.x = Math.round(a.fx); a.y = Math.round(a.fy);
    a.hx = 1; a.hy = -1; a.frame ^= 1;
    a.dir = wind >= 0 ? 14 : 10;
    if (a.fy < 1 || a.fx < 0 || a.fx >= sim.world.W) {
      a.x = AS.clamp(a.x, 0, sim.world.W - 1); a.y = Math.max(0, a.y);
      col.stats.alatesFlown++;
      col.kill(a, 'flew away');
    }
  }

  // ---- sprites -------------------------------------------------------------------------------
  // Shapes in template space (facing +x, y down). Rasterised for 16 headings x 2 leg frames.
  function shapesFor(kind, s) {
    const E = (cx, cy, rx, ry, part) => ({ t: 'e', cx: cx * s, cy: cy * s, rx: rx * s, ry: ry * s, part });
    const L = (x0, y0, x1, y1, part) => ({ t: 'l', x0: x0 * s, y0: y0 * s, x1: x1 * s, y1: y1 * s, part });
    const legsA = [L(-0.1, 0.0, -1.5, 1.4, 3), L(0.25, 0.1, 0.35, 1.5, 3), L(0.6, 0.0, 1.9, 1.3, 3)];
    const legsB = [L(-0.1, 0.0, -0.8, 1.5, 3), L(0.25, 0.1, 1.1, 1.5, 3), L(0.6, 0.0, 1.2, 1.45, 3)];
    let body;
    if (kind === 'queen') {
      body = [E(2.1, -0.75, 0.8, 0.75, 0), E(0.3, -0.55, 1.25, 0.82, 1), E(-1.0, -0.3, 0.5, 0.5, 1), E(-3.4, -0.7, 2.2, 1.35, 2), L(2.5, -1.3, 3.4, -2.2, 3)];
      const la = [L(-0.3, 0, -1.9, 1.6, 3), L(0.3, 0.15, 0.4, 1.7, 3), L(0.8, 0, 2.2, 1.5, 3)];
      const lb = [L(-0.3, 0, -1.1, 1.7, 3), L(0.3, 0.15, 1.3, 1.7, 3), L(0.8, 0, 1.6, 1.65, 3)];
      return [body.concat(la), body.concat(lb)];
    }
    if (kind === 'soldier') {
      body = [E(2.0, -0.75, 1.1, 1.0, 0), L(3.0, -0.3, 3.6, -0.1, 0), E(0.25, -0.4, 1.0, 0.65, 1), E(-0.95, -0.15, 0.45, 0.45, 1), E(-2.5, -0.5, 1.45, 1.05, 2), L(2.6, -1.6, 3.5, -2.4, 3)];
    } else if (kind === 'male' || kind === 'princess') {
      const big = kind === 'princess';
      body = [E(1.7, -0.6, 0.6, 0.6, 0), E(0.25, -0.45, 1.1, 0.72, 1), E(-0.95, -0.15, 0.45, 0.45, 1),
        E(big ? -2.8 : -2.3, -0.5, big ? 1.9 : 1.3, big ? 1.15 : 0.85, 2), E(-1.6, -1.75, 2.9, 0.62, 5), L(2.0, -1.0, 2.9, -1.9, 3)];
    } else {
      body = [E(1.75, -0.6, 0.7, 0.66, 0), E(0.25, -0.35, 0.95, 0.62, 1), E(-0.85, -0.15, 0.45, 0.45, 1), E(-2.4, -0.45, 1.45, 1.0, 2), L(2.1, -1.1, 3.0, -2.1, 3)];
    }
    return [body.concat(legsA), body.concat(legsB)];
  }

  function inside(sh, x, y) {
    if (sh.t === 'e') { const dx = (x - sh.cx) / sh.rx, dy = (y - sh.cy) / sh.ry; return dx * dx + dy * dy <= 1; }
    const vx = sh.x1 - sh.x0, vy = sh.y1 - sh.y0;
    const t = AS.clamp(((x - sh.x0) * vx + (y - sh.y0) * vy) / (vx * vx + vy * vy), 0, 1);
    const px = sh.x0 + vx * t - x, py = sh.y0 + vy * t - y;
    return px * px + py * py <= 0.2;
  }

  function raster(shapes, dirIdx) {
    const phi = dirIdx * Math.PI / 8;
    const mirror = dirIdx > 4 && dirIdx < 12;
    const th = mirror ? phi - Math.PI : phi;
    const c = Math.cos(-th), s = Math.sin(-th);
    const out = [];
    for (let py = -6; py <= 6; py++) {
      for (let px = -7; px <= 7; px++) {
        let tx = px * c - py * s, ty = px * s + py * c;
        if (mirror) tx = -tx;
        // body parts win over legs, legs over wings
        let part = -1, prio = 99;
        for (const sh of shapes) {
          if (!inside(sh, tx, ty)) continue;
          const p = sh.part === 5 ? 4 : sh.part;
          if (p < prio) { prio = p; part = sh.part; }
        }
        if (part < 0) continue;
        // a glossy highlight on the top of the gaster / head
        if (part === 2 || part === 0) {
          const g = shapes.find((sh) => sh.part === part && sh.t === 'e');
          if (g && ty < g.cy - g.ry * 0.45 && tx < g.cx + g.rx * 0.2) part = part === 2 ? 4 : 6;
        }
        out.push([px, py, part]);
      }
    }
    // mouth point for carried items
    const mx = 2.7, my = -0.3;
    let rx = mirror ? -mx : mx;
    const cc = Math.cos(th), ss = Math.sin(th);
    const mouth = [Math.round(rx * cc - my * ss), Math.round(rx * ss + my * cc)];
    return { px: out, mouth };
  }

  AS.buildAntSprites = function (species) {
    const s = species.size;
    const kinds = { worker: s * 0.95, soldier: s * 1.1, queen: s * 1.0, male: s * 0.85, princess: s * 1.0 };
    const out = {};
    for (const k in kinds) {
      const frames = shapesFor(k, kinds[k]);
      out[k] = [];
      for (let d = 0; d < 16; d++) out[k].push([raster(frames[0], d), raster(frames[1], d)]);
    }
    const col = species.colors;
    const mk = (h, light) => { const c = AS.hexRgb(h); return light ? AS.rgb(...AS.mixRgb(c, [205, 170, 125], light)) : AS.rgb(c[0], c[1], c[2]); };
    const pal = (light) => [
      mk(col.head, light), mk(col.thorax, light), mk(col.gaster, light), mk(col.legs, light),
      AS.rgb(...AS.mixRgb(AS.hexRgb(col.gaster), [255, 255, 255], 0.22 + (light || 0) * 0.3)),
      AS.rgb(214, 224, 232),
      AS.rgb(...AS.mixRgb(AS.hexRgb(col.head), [255, 255, 255], 0.18 + (light || 0) * 0.3)),
    ];
    out.pal = pal(0);
    out.palCallow = pal(0.5);
    out.palMale = pal(0).map((c, k) => (k < 3 ? AS.blendU32(c, 0xff000000, 0.25) : c));
    return out;
  };

  const ITEM = {};
  // ---- roles: colour key used by the role pips and the Roles view --------------------------
  AS.ROLES = {
    nurse: { name: 'Nurse', color: '#f5ecd2' },
    dig: { name: 'Digger', color: '#d98f4e' },
    forage: { name: 'Forager', color: '#7fd65c' },
    scout: { name: 'Scout', color: '#f4d84a' },
    trash: { name: 'Cleaner', color: '#a7ad92' },
    defend: { name: 'Defender', color: '#ef5a48' },
    soldier: { name: 'Soldier', color: '#c43d30' },
    rest: { name: 'Resting', color: '#8f877b' },
    alate: { name: 'Winged', color: '#e2a2dc' },
    queen: { name: 'Queen', color: '#f2c94c' },
  };
  const ROLE_U32 = {}, ROLE_PAL = {};
  for (const k in AS.ROLES) {
    const c = AS.hexRgb(AS.ROLES[k].color);
    ROLE_U32[k] = AS.rgb(c[0], c[1], c[2]);
    const sh = (f) => AS.rgb(...AS.shadeRgb(c, f));
    ROLE_PAL[k] = [sh(0.9), sh(1), sh(0.78), sh(0.45), sh(1.18), AS.rgb(214, 224, 232), sh(1.12)];
  }
  AS.roleOf = function (a) {
    if (a.caste === 'queen') return 'queen';
    if (a.caste === 'male' || a.caste === 'princess') return 'alate';
    if (a.caste === 'soldier') return a.task === 'defend' ? 'defend' : 'soldier';
    return AS.ROLES[a.task] ? a.task : 'rest';
  };

  AS.drawAnt = function (r, a, col) {
    const sp = col.sprites;
    const set = sp[a.caste] || sp.worker;
    const spr = set[a.dir][a.frame];
    const mode = r.show ? r.show.roles : 'off';
    const role = mode !== 'off' && !a.raider ? AS.roleOf(a) : null;
    const pal = mode === 'tint' && role ? ROLE_PAL[role] : a.caste === 'male' ? sp.palMale : a.callow > 0 ? sp.palCallow : sp.pal;
    const flying = a.state === 'fly';
    if (mode === 'pips' && role && role !== 'rest' && role !== 'queen' && !flying && r.cam.zoom >= 2.5) {
      const c = ROLE_U32[role];
      r.plot(a.x, a.y - 4, c); r.plot(a.x + 1, a.y - 4, c);
    }
    const px = spr.px;
    for (let k = 0; k < px.length; k++) {
      const p = px[k];
      if (p[2] === 5) {
        if (flying || (col.sim.time.tick & 8)) r.plot(a.x + p[0], a.y + p[1], pal[5]);
        else r.plot(a.x + p[0], a.y + p[1], pal[5]);
        continue;
      }
      if (flying && p[2] === 3) continue;
      r.plot(a.x + p[0], a.y + p[1], pal[p[2]]);
    }
    if (a.carry) {
      const mx = a.x + spr.mouth[0], my = a.y + spr.mouth[1];
      let c;
      if (a.carry === CARRY.BROOD) c = 0xffe6f2f6;
      else if (a.carry === CARRY.FOOD) c = ITEM['f' + a.carrySub] || (ITEM['f' + a.carrySub] = r.lut[((((AS.VIS.FOOD_BASE + (a.carrySub <= 5 ? a.carrySub : 0)) * 4 + 2) * 8) * 2) * 8]);
      else if (a.carry === CARRY.TRASH) c = a.carryMat === M.CORPSE ? 0xff1b2129 : 0xff6a7a60;
      else c = r.lut[((((AS.visualId(a.carryMat, a.carrySub)) * 4 + 1) * 8) * 2) * 8];
      r.plot(mx, my, c);
      if (a.carry === CARRY.FOOD || a.carry === CARRY.BROOD) r.plot(mx + (spr.mouth[0] > 0 ? 1 : -1), my, c);
    }
  };
})(window.AS);
