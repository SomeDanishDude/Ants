'use strict';
// Mouse / keyboard input and the god & manager tools.
(function (AS) {
  const M = AS.M, P = AS.MP;

  class Input {
    constructor(game) {
      this.game = game;
      this.canvas = game.canvas;
      this.keys = new Set();
      this.drag = null;
      this.painting = false;
      this.mouse = { x: 0, y: 0, wx: 0, wy: 0, inside: false };
      const c = this.canvas;
      c.addEventListener('contextmenu', (e) => e.preventDefault());
      c.addEventListener('pointerdown', (e) => this.down(e));
      window.addEventListener('pointermove', (e) => this.move(e));
      window.addEventListener('pointerup', (e) => this.up(e));
      c.addEventListener('wheel', (e) => { e.preventDefault(); this.game.renderer.zoomAt(e.clientX, e.clientY, e.deltaY < 0 ? 1 : -1); this.game.renderer.follow = this.game.renderer.follow; }, { passive: false });
      c.addEventListener('pointerleave', () => { this.mouse.inside = false; game.ui.el.tip.style.display = 'none'; });
      window.addEventListener('keydown', (e) => this.key(e, true));
      window.addEventListener('keyup', (e) => this.key(e, false));
      window.addEventListener('blur', () => this.keys.clear());
    }

    world(e) { return this.game.renderer.screenToWorld(e.clientX, e.clientY); }

    down(e) {
      if (!this.game.sim || this.game.menuOpen) return;
      this.canvas.setPointerCapture && this.canvas.setPointerCapture(e.pointerId);
      const tool = this.game.ui.tool;
      if (e.button === 1 || e.button === 2 || (e.button === 0 && tool === 'inspect')) {
        this.drag = { x: e.clientX, y: e.clientY, cx: this.game.renderer.cam.x, cy: this.game.renderer.cam.y, moved: false, button: e.button };
        return;
      }
      if (e.button === 0) {
        this.painting = true;
        const [wx, wy] = this.world(e);
        this.lastPaint = null;
        this.apply(wx, wy, true);
      }
    }
    move(e) {
      const r = this.game.renderer;
      this.mouse.x = e.clientX; this.mouse.y = e.clientY; this.mouse.inside = e.target === this.canvas;
      if (!this.game.sim) return;
      const [wx, wy] = this.world(e);
      this.mouse.wx = wx; this.mouse.wy = wy;
      if (this.drag) {
        const dx = e.clientX - this.drag.x, dy = e.clientY - this.drag.y;
        if (Math.abs(dx) + Math.abs(dy) > 4) this.drag.moved = true;
        if (this.drag.moved) {
          r.follow = null;
          if (this.game.director.on) this.game.director.toggle(false);
          r.cam.x = this.drag.cx - dx * r.dpr / r.cam.zoom;
          r.cam.y = this.drag.cy - dy * r.dpr / r.cam.zoom;
          r.clampCam();
        }
        return;
      }
      if (this.mouse.inside && !this.painting) this.game.ui.hover(e.clientX, e.clientY, wx, wy);
    }
    up(e) {
      if (this.drag) {
        if (!this.drag.moved && this.drag.button === 0 && this.game.sim) {
          const [wx, wy] = this.world(e);
          this.game.ui.select(Math.floor(wx), Math.floor(wy));
        }
        this.drag = null;
      }
      this.painting = false;
    }

    // called every frame: continuous painting and keyboard panning
    frame(dt) {
      const r = this.game.renderer;
      const sp = 600 * dt / r.cam.zoom * r.dpr;
      let mx = 0, my = 0;
      if (this.keys.has('a') || this.keys.has('arrowleft')) mx -= 1;
      if (this.keys.has('d') || this.keys.has('arrowright')) mx += 1;
      if (this.keys.has('w') || this.keys.has('arrowup')) my -= 1;
      if (this.keys.has('s') || this.keys.has('arrowdown')) my += 1;
      if ((mx || my) && this.game.director.on) this.game.director.toggle(false);
      if (mx || my) { r.follow = null; r.cam.x += mx * sp * (this.keys.has('shift') ? 3 : 1); r.cam.y += my * sp * (this.keys.has('shift') ? 3 : 1); r.clampCam(); }
      if (this.painting && this.mouse.inside) {
        const tool = this.game.ui.tool;
        if (['water', 'food', 'soil', 'rock', 'erase', 'plan', 'unplan'].includes(tool)) this.apply(this.mouse.wx, this.mouse.wy, false);
      }
    }

    key(e, isDown) {
      if (e.target && (e.target.tagName === 'INPUT' || e.target.tagName === 'SELECT' || e.target.tagName === 'TEXTAREA')) return;
      const k = e.key.toLowerCase();
      if (!isDown) { this.keys.delete(k); return; }
      if (this.game.menuOpen) { if (k === 'escape' && this.game.sim) this.game.hideMenu(); return; }
      this.keys.add(k);
      const ui = this.game.ui, r = this.game.renderer;
      if (k === 'tab') { e.preventDefault(); ui.togglePanel(); return; }
      if (k === ' ') { e.preventDefault(); this.game.setSpeed(this.game.speed === 0 ? (this.game.lastSpeed || 1) : 0); return; }
      const speeds = { 1: 1, 2: 2, 3: 4, 4: 8, 5: 16, 6: 32 };
      if (speeds[k]) { this.game.setSpeed(speeds[k]); return; }
      if (k === '+' || k === '=') { r.zoomAt(window.innerWidth / 2, window.innerHeight / 2, 1); return; }
      if (k === '-' || k === '_') { r.zoomAt(window.innerWidth / 2, window.innerHeight / 2, -1); return; }
      if (k === 'h') { ui.setHidden(!ui.hidden); return; }
      if (k === 'p') { r.show.plan = !r.show.plan; ui.planLocked = r.show.plan; return; }
      if (k === 'm') { r.show.moisture = !r.show.moisture; return; }
      if (k === 't') { r.show.pher = !r.show.pher; return; }
      if (k === 'r') { ui.cycleRoles(); return; }
      if (k === 'o') { ui.toggleDirector(); return; }
      if (k === 'v') { const s = this.game.sim.selected; r.follow = r.follow ? null : (s && s.alive ? s : null); return; }
      if (k === 'escape') { ui.setTool('inspect'); this.game.sim.selected = null; r.follow = null; return; }
      const t = AS.TOOLS.find((x) => x.key.toLowerCase() === k);
      if (t) ui.setTool(t.id);
    }

    // ---- tools -----------------------------------------------------------------------------------
    apply(wx, wy, first) {
      const g = this.game, sim = g.sim, ui = g.ui, w = sim.world, W = w.W, rng = sim.rand;
      const x = Math.floor(wx), y = Math.floor(wy);
      const r = ui.brush;
      const tool = ui.tool;
      const disc = (fn, density = 1) => {
        for (let dy = -r; dy <= r; dy++) for (let dx = -r; dx <= r; dx++) {
          if (dx * dx + dy * dy > r * r + 0.5) continue;
          if (density < 1 && rng.next() > density) continue;
          const xx = x + dx, yy = y + dy;
          if (!w.inb(xx, yy) || xx < 1 || xx > W - 2 || yy > w.H - 2) continue;
          fn(yy * W + xx, xx, yy);
        }
      };
      switch (tool) {
        case 'plan': sim.nest.designate(wx, wy, Math.max(1.2, r * 0.6), true); break;
        case 'unplan': sim.nest.designate(wx, wy, r, false); break;
        case 'water': disc((i) => { if (w.mat[i] === M.AIR) w.set(i, M.WATER, rng.int(2)); }, 0.35); break;
        case 'food': disc((i) => { if (w.mat[i] === M.AIR) w.set(i, M.FOOD, ui.opts.food); }, first ? 0.5 : 0.08); break;
        case 'soil': {
          const m = ui.opts.soil;
          disc((i) => {
            if (w.mat[i] !== M.AIR && w.mat[i] !== M.WATER) return;
            if (m === M.SNOW) w.set(i, M.SNOW, 0);
            else if (ui.opts.soilMode === 'loose') w.set(i, M.LOOSE, m);
            else { w.set(i, m, 0); w.moist[i] = 90; }
          }, ui.opts.soilMode === 'loose' ? 0.3 : 1);
          break;
        }
        case 'rock': disc((i) => { if (w.mat[i] !== M.BEDROCK) { w.set(i, M.ROCK, 0); w.shade[i] = 90 + rng.int(120); } }); break;
        case 'erase': disc((i) => { if (w.mat[i] !== M.BEDROCK && w.mat[i] !== M.AIR) { w.set(i, M.AIR, 0); w.moist[i] = 0; } }); break;
        case 'chamber': {
          if (!first) break;
          const size = [[7, 4], [10, 5], [14, 7]][ui.opts.chamberSize];
          const c = sim.nest.tryChamber(ui.opts.chamber, x, y, size[0], size[1], { player: true, shallowOk: true });
          if (c) ui.notice(`${AS.CHAMBER_TYPES[c.type].name} planned. Connect it to the nest with a tunnel (B).`, 'good');
          else ui.notice('Can\'t place a chamber there (rock, roots, too shallow, too close to another chamber, or below the water table).', 'bad');
          break;
        }
        case 'creature': {
          if (!first) break;
          const t = ui.opts.creature;
          if (t === 'raider') sim.events.raid();
          else if (t === 'worm') { for (let k = 0; k < 4; k++) sim.creatures.spawn('worm', x + k * 3, w.groundAir(AS.clamp(x + k * 3, 0, W - 1)), { dir: rng.sign() }); }
          else if (t === 'mole') { const c = sim.creatures.spawn('mole', x, Math.max(y, w.surf[x] + 10)); c.dir = x < W / 2 ? 1 : -1; ui.notice('A mole starts tunneling...', 'bad'); }
          else if (t === 'bird') sim.creatures.spawn('bird', x < W / 2 ? -10 : W + 10, Math.min(y, w.surfBase - 30));
          else {
            const yy = w.bg[y * W + x] ? y : w.groundAir(x);
            sim.creatures.spawn(t, x, yy);
            ui.notice(`You release a ${AS.CREATURES[t].name.toLowerCase()}.`);
          }
          break;
        }
        case 'lightning': if (first) sim.weather.strike(AS.clamp(x, 1, W - 2)); break;
      }
    }
  }
  AS.Input = Input;
})(window.AS);
