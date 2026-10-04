'use strict';
// Save / load: compressed snapshot stored in IndexedDB (falls back to localStorage), plus file export/import.
(function (AS) {
  const DB = 'ant-colony', STORE = 'saves';

  function openDB() {
    return new Promise((res, rej) => {
      if (!window.indexedDB) { rej(new Error('no indexedDB')); return; }
      const req = indexedDB.open(DB, 1);
      req.onupgradeneeded = () => req.result.createObjectStore(STORE);
      req.onsuccess = () => res(req.result);
      req.onerror = () => rej(req.error);
    });
  }
  async function idbPut(key, val) {
    const db = await openDB();
    return new Promise((res, rej) => {
      const tx = db.transaction(STORE, 'readwrite');
      tx.objectStore(STORE).put(val, key);
      tx.oncomplete = () => res(); tx.onerror = () => rej(tx.error);
    });
  }
  async function idbGet(key) {
    const db = await openDB();
    return new Promise((res, rej) => {
      const tx = db.transaction(STORE, 'readonly');
      const r = tx.objectStore(STORE).get(key);
      r.onsuccess = () => res(r.result); r.onerror = () => rej(r.error);
    });
  }
  async function idbDel(key) {
    const db = await openDB();
    return new Promise((res) => { const tx = db.transaction(STORE, 'readwrite'); tx.objectStore(STORE).delete(key); tx.oncomplete = () => res(); });
  }

  async function compress(bytes) {
    if (!window.CompressionStream) return bytes;
    const cs = new Blob([bytes]).stream().pipeThrough(new CompressionStream('gzip'));
    return new Uint8Array(await new Response(cs).arrayBuffer());
  }
  async function decompress(bytes) {
    if (!window.DecompressionStream) return bytes;
    const ds = new Blob([bytes]).stream().pipeThrough(new DecompressionStream('gzip'));
    return new Uint8Array(await new Response(ds).arrayBuffer());
  }
  function toB64(u8) { let s = ''; for (let i = 0; i < u8.length; i += 0x8000) s += String.fromCharCode.apply(null, u8.subarray(i, i + 0x8000)); return btoa(s); }
  function fromB64(b) { const s = atob(b); const u = new Uint8Array(s.length); for (let i = 0; i < s.length; i++) u[i] = s.charCodeAt(i); return u; }

  // ---- snapshot -----------------------------------------------------------------------------
  function snapshot(sim) {
    const w = sim.world, col = sim.colony, nest = sim.nest;
    const antKeys = ['id', 'caste', 'x', 'y', 'hx', 'hy', 'dir', 'age', 'life', 'maxHp', 'hp', 'speed', 'task', 'state', 'carry', 'carryMat', 'carrySub', 'carryMoist', 'memX', 'memY', 'trail', 'wdir', 'callow', 'outT', 'dumpX', 'fx', 'fy', 'drown', 'portions'];
    const meta = {
      v: 1, seed: sim.seed, biome: sim.biomeKey, species: sim.speciesKey, W: w.W, H: w.H, startDay: sim.startDay,
      tick: sim.time.tick, rand: sim.rand.getState(),
      world: { waterTable: w.waterTable, surfBase: w.surfBase, minSurf: w.minSurf, surfaceRocks: w.surfaceRocks },
      plants: sim.plants.list.map((p) => { const q = Object.assign({}, p); delete q.bounds; return q; }),
      plantsNext: sim.plants.nextId,
      weather: (({ state, timeLeft, next, warned, cloud, rain, wind, windDir, fog, tempOffset, tempNoise, droughtDays, clouds, stormCount }) =>
        ({ state, timeLeft, next, warned, cloud, rain, wind, windDir, fog, tempOffset, tempNoise, droughtDays, clouds, stormCount }))(sim.weather),
      physics: { seasonalWT: sim.physics.seasonalWT, collapseMul: sim.physics.collapseMul, collapses: sim.physics.collapses },
      events: { mastDays: sim.events.mastDays, droughtDays: sim.events.droughtDays, tempShift: sim.events.tempShift, shiftTarget: sim.events.shiftTarget, shiftDays: sim.events.shiftDays, enabled: sim.events.enabled },
      nest: {
        chambers: nest.chambers.map((c) => ({ id: c.id, type: c.type, cx: c.cx, cy: c.cy, rx: c.rx, ry: c.ry, player: c.player, cells: Array.from(c.cells) })),
        entrances: nest.entrances.map((e) => ({ x: e.x, y: e.y, id: e.id, plug: e.plug || [] })),
        tunnelPts: nest.tunnelPts, nextId: nest.nextId, autoPlan: nest.autoPlan, plugged: nest.plugged, lastExpand: nest.lastExpand,
      },
      colony: {
        ants: col.ants.filter((a) => a.alive).map((a) => {
          const o = antKeys.map((k) => a[k]);
          o.push(a.carryRef ? a.carryRef.id : 0);
          return o;
        }),
        antKeys,
        brood: col.brood.filter((b) => b.alive).map((b) => [b.id, b.stage, b.caste, b.x, b.y, b.age, b.meals, b.carried ? 1 : 0, b.cell]),
        queenId: col.queen ? col.queen.id : 0,
        nextId: col.nextId, upgrades: Array.from(col.upgrades), priority: col.priority, soldierRatio: col.soldierRatio,
        stats: col.stats, history: col.history, foodSpots: col.foodSpots, flightYear: col.flightYear, dead: col.dead,
        foodDebt: col.foodDebt, eggAcc: col.eggAcc,
      },
      chronicle: sim.chronicle, story: sim.storyKeeper ? sim.storyKeeper.save() : null,
      creatures: sim.creatures.list.filter((c) => c.alive && c.type !== 'raider').map((c) => { const o = Object.assign({}, c); o.trail = []; o.target = null; o.carry = null; return o; }),
    };
    const parts = [w.mat, w.sub, w.moist, w.flags, w.bg, new Uint8Array(w.surf.buffer.slice(0))];
    let len = 0; for (const p of parts) len += p.length;
    const bin = new Uint8Array(len);
    let o = 0; for (const p of parts) { bin.set(p, o); o += p.length; }
    return { meta, bin };
  }

  function restore(meta, bin) {
    const sim = new AS.Sim({ seed: meta.seed, biome: meta.biome, species: meta.species, W: meta.W, H: meta.H, randState: meta.rand, restoring: true });
    const w = sim.world, N = w.N;
    let o = 0;
    for (const arr of [w.mat, w.sub, w.moist, w.flags, w.bg]) { arr.set(bin.subarray(o, o + N)); o += N; }
    w.surf.set(new Int16Array(bin.slice(o, o + w.W * 2).buffer));
    Object.assign(w, meta.world);
    w.chunk.fill(3);
    sim.startDay = meta.startDay;
    sim.time.tick = meta.tick;
    // plants
    sim.plants.list = meta.plants;
    sim.plants.nextId = meta.plantsNext;
    sim.plants.dirty = true; sim.plants.drawnSeason = -1;
    Object.assign(sim.weather, meta.weather);
    Object.assign(sim.physics, meta.physics);
    Object.assign(sim.events, meta.events);
    // nest
    const nest = sim.nest;
    nest.chamberMap.fill(0);
    nest.chambers = meta.nest.chambers.map((c) => {
      const ch = Object.assign({}, c, { floorY: Math.floor(c.cy + c.ry * 0.55), food: 0, cap: Math.round(c.cells.length * 0.55) });
      for (const i of ch.cells) nest.chamberMap[i] = ch.id;
      return ch;
    });
    nest.queenChamber = nest.chambers.find((c) => c.type === 'queen') || null;
    nest.entrances = meta.nest.entrances;
    nest.tunnelPts = meta.nest.tunnelPts;
    nest.nextId = meta.nest.nextId; nest.autoPlan = meta.nest.autoPlan; nest.plugged = meta.nest.plugged; nest.lastExpand = meta.nest.lastExpand;
    nest.planned = [];
    for (let i = 0; i < N; i++) if (w.flags[i] & AS.FLAG.PLAN) nest.planned.push(i);
    // colony
    const col = sim.colony, cm = meta.colony;
    col.ants = []; col.brood = []; col.broodAt = new Map();
    const broodById = new Map();
    for (const [id, stage, caste, x, y, age, meals, carried, cell] of cm.brood) {
      const b = { id, stage, caste, x, y, age, meals, wet: 0, alive: true, carried: !!carried, misplaced: false, cell };
      col.brood.push(b); broodById.set(id, b);
      if (!b.carried) col.broodAt.set(cell, b);
    }
    for (const row of cm.ants) {
      const a = new AS.Ant(0, 'worker', 0, 0, col);
      cm.antKeys.forEach((k, idx) => { a[k] = row[idx]; });
      const ref = row[cm.antKeys.length];
      if (ref && broodById.has(ref)) a.carryRef = broodById.get(ref);
      else if (a.carry === AS.CARRY.BROOD) a.carry = 0;
      col.ants.push(a);
    }
    col.queen = col.ants.find((a) => a.id === cm.queenId) || null;
    col.nextId = cm.nextId;
    col.upgrades = new Set(cm.upgrades);
    col.priority = cm.priority; col.soldierRatio = cm.soldierRatio;
    col.stats = cm.stats; col.history = cm.history; col.foodSpots = cm.foodSpots; col.flightYear = cm.flightYear; col.dead = cm.dead;
    col.foodDebt = cm.foodDebt || 0; col.eggAcc = cm.eggAcc || 0;
    col.lastDay = sim.time.day;
    sim.creatures.list = meta.creatures || [];
    sim.chronicle = meta.chronicle || [];
    if (sim.storyKeeper) { sim.storyKeeper = new AS.StoryKeeper(sim); sim.storyKeeper.load(meta.story); }
    nest.refresh();
    col.refreshStores();
    sim.nav.computeAll();
    return sim;
  }

  AS.Save = {
    async save(sim, key = 'autosave') {
      const { meta, bin } = snapshot(sim);
      const json = new TextEncoder().encode(JSON.stringify(meta));
      const head = new Uint8Array(8);
      new DataView(head.buffer).setUint32(0, json.length);
      const all = new Uint8Array(8 + json.length + bin.length);
      all.set(head, 0); all.set(json, 8); all.set(bin, 8 + json.length);
      const packed = await compress(all);
      const info = { day: sim.dayNumber, ants: sim.colony.population, biome: sim.biome.name, species: sim.species.name, seed: sim.seed, when: Date.now() };
      try { await idbPut(key, { packed, info }); }
      catch (e) { localStorage.setItem('antsave:' + key, JSON.stringify({ info, b64: toB64(packed) })); }
      return packed;
    },
    async info(key = 'autosave') {
      try { const r = await idbGet(key); if (r) return r.info; } catch (e) { /* fall through */ }
      const ls = localStorage.getItem('antsave:' + key);
      return ls ? JSON.parse(ls).info : null;
    },
    async load(key = 'autosave') {
      let packed = null;
      try { const r = await idbGet(key); if (r) packed = r.packed; } catch (e) { /* fall through */ }
      if (!packed) { const ls = localStorage.getItem('antsave:' + key); if (ls) packed = fromB64(JSON.parse(ls).b64); }
      if (!packed) return null;
      return this.unpack(packed);
    },
    async unpack(packed) {
      const all = await decompress(packed instanceof Uint8Array ? packed : new Uint8Array(packed));
      const jl = new DataView(all.buffer, all.byteOffset, 8).getUint32(0);
      const meta = JSON.parse(new TextDecoder().decode(all.subarray(8, 8 + jl)));
      return restore(meta, all.subarray(8 + jl));
    },
    async remove(key = 'autosave') { try { await idbDel(key); } catch (e) { /* ignore */ } localStorage.removeItem('antsave:' + key); },
    async exportFile(sim) {
      const packed = await this.save(sim, 'autosave');
      const blob = new Blob([packed], { type: 'application/octet-stream' });
      const a = document.createElement('a');
      a.href = URL.createObjectURL(blob);
      a.download = `ant-colony-${sim.seed}-day${sim.dayNumber}.antsave`;
      document.body.appendChild(a); a.click(); a.remove();
      setTimeout(() => URL.revokeObjectURL(a.href), 2000);
    },
  };
})(window.AS);
