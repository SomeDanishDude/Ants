'use strict';
// Game: main loop, menu, world creation, autosave.
(function (AS) {
  const h = AS.h;

  class Game {
    constructor() {
      this.canvas = document.getElementById('game');
      this.renderer = new AS.Renderer(this.canvas);
      this.ui = new AS.UI(this);
      this.input = new AS.Input(this);
      this.director = new AS.Director(this);
      this.slowOnEvents = true;
      try { this.slowOnEvents = localStorage.getItem('ant:slowOnEvents') !== '0'; } catch (e) { /* ignore */ }
      this.speed = 1; this.lastSpeed = 1;
      this.showFps = false;
      this.menuOpen = false;
      this.sim = null;
      this.acc = 0; this.last = performance.now();
      this.fps = 0; this.frames = 0; this.fpsT = 0; this.tps = 0; this.ticks = 0;
      this.uiT = 0;
      this.renderer.resize();
      window.addEventListener('resize', () => this.renderer.resize());
      this.buildMenu();
      this.loop = this.loop.bind(this);
      // a fresh random world runs behind the menu
      this.start(new AS.Sim({}), true);
      this.showMenu();
      requestAnimationFrame(this.loop);
      setInterval(() => this.autosave(), 120000);
      document.addEventListener('visibilitychange', () => { if (document.hidden) this.autosave(); });
      window.addEventListener('pagehide', () => this.autosave());
    }

    start(sim, demo = false) {
      this.sim = sim;
      sim.renderer = this.renderer;
      this.renderer.attach(sim);
      this.renderer.follow = null;
      this.demo = demo;
      this.ui.lastSeason = undefined;
      if (!demo) {
        this.hideMenu();
        this.setSpeed(1);
        const s = sim.species, col = sim.colony;
        this.ui.notice(`Welcome to the ${sim.biome.name.toLowerCase()}. Your ${s.name.toLowerCase()} colony has ${col.workers} workers and a queen.`, 'good');
        this.ui.notice('Tab opens the colony panel. Hover anything to inspect it.', 'info');
      }
    }

    setSpeed(s) {
      if (s > 0) this.lastSpeed = s;
      this.speed = s;
    }

    loop(now) {
      const dt = Math.min(0.1, (now - this.last) / 1000);
      this.last = now;
      const sim = this.sim;
      if (sim) {
        const spd = this.menuOpen ? 1 : this.speed;
        this.acc += dt * AS.TPS * spd;
        const t0 = performance.now();
        let n = 0;
        while (this.acc >= 1) {
          sim.tick();
          this.acc -= 1; n++;
          if (performance.now() - t0 > 24) { this.acc = 0; break; }
        }
        this.ticks += n;
        if (sim.nav) sim.nav.frame();
        if (!this.menuOpen) this.director.frame();
        this.input.frame(dt);
        this.renderer.frame(sim, dt, spd);
        this.drawCursor();
        this.uiT += dt;
        if (this.uiT > 0.25) { this.uiT = 0; if (!this.menuOpen) this.ui.update(this.fps); }
      }
      this.frames++;
      this.fpsT += dt;
      if (this.fpsT >= 1) { this.fps = this.frames; this.tps = this.ticks; this.frames = 0; this.ticks = 0; this.fpsT = 0; }
      requestAnimationFrame(this.loop);
    }

    // brush / chamber preview under the mouse
    drawCursor() {
      const ui = this.ui, m = this.input.mouse, r = this.renderer;
      if (this.menuOpen || !m.inside || ui.hidden) return;
      const t = AS.TOOLS.find((x) => x.id === ui.tool);
      const ctx = r.ctx, z = r.cam.zoom;
      const [sx, sy] = r.worldToScreen(Math.floor(m.wx) + 0.5, Math.floor(m.wy) + 0.5);
      ctx.save();
      ctx.lineWidth = Math.max(1, r.dpr);
      if (t.brush) {
        const rad = (ui.tool === 'plan' ? Math.max(1.2, ui.brush * 0.6) : ui.brush) * z + z / 2;
        ctx.strokeStyle = ui.tool === 'unplan' || ui.tool === 'erase' ? 'rgba(255,120,100,0.9)' : 'rgba(255,240,200,0.9)';
        ctx.setLineDash([4, 4]);
        ctx.beginPath(); ctx.arc(sx, sy, rad, 0, Math.PI * 2); ctx.stroke();
      } else if (ui.tool === 'chamber') {
        const size = [[7, 4], [10, 5], [14, 7]][ui.opts.chamberSize];
        ctx.strokeStyle = 'rgba(255,240,200,0.9)';
        ctx.setLineDash([4, 4]);
        ctx.beginPath(); ctx.ellipse(sx, sy, size[0] * z, size[1] * z, 0, Math.PI, 0); ctx.lineTo(sx + size[0] * z, sy + size[1] * 0.55 * z); ctx.lineTo(sx - size[0] * z, sy + size[1] * 0.55 * z); ctx.closePath(); ctx.stroke();
      } else if (ui.tool === 'lightning' || ui.tool === 'creature') {
        ctx.strokeStyle = 'rgba(255,240,200,0.9)';
        ctx.beginPath(); ctx.arc(sx, sy, 3 * z, 0, Math.PI * 2); ctx.stroke();
      }
      // selection ring
      const s = this.sim.selected;
      if (s && s.alive) {
        const [ax, ay] = r.worldToScreen(s.x + 0.5, s.y + 0.5);
        ctx.setLineDash([]);
        ctx.strokeStyle = 'rgba(255,220,120,0.95)';
        ctx.beginPath(); ctx.arc(ax, ay, Math.max(10, 6 * z), 0, Math.PI * 2); ctx.stroke();
      }
      ctx.restore();
    }

    async autosave() {
      if (!this.sim || this.demo || this.saving) return;
      this.saving = true;
      try { await AS.Save.save(this.sim); } catch (e) { console.warn('autosave failed', e); }
      this.saving = false;
    }

    // ---- menu -------------------------------------------------------------------------------
    buildMenu() {
      const opt = (v, t) => h('option', { value: v }, t);
      this.m = {};
      const biomes = Object.entries(AS.BIOMES).map(([k, b]) => opt(k, b.name));
      const species = Object.entries(AS.SPECIES).map(([k, s]) => opt(k, `${s.name} (${s.latin})`));
      this.m.seed = h('input', { type: 'text', placeholder: 'random', maxlength: 24, spellcheck: 'false' });
      this.m.biome = h('select', {}, opt('', '🎲 Random'), ...biomes);
      this.m.species = h('select', {}, opt('', '🎲 Random (fits the biome)'), ...species);
      this.m.start = h('select', {}, opt('young', 'Young colony (queen + ~18 workers)'), opt('founding', 'Lone founding queen (hard)'));
      this.m.season = h('select', {}, opt('', '🎲 Random (spring or summer)'), opt('0', 'Spring'), opt('1', 'Summer'), opt('2', 'Autumn'), opt('3', 'Winter'));
      this.m.cont = h('div', { class: 'm-cont' });
      this.m.here = h('div', { class: 'm-here' });
      const form = h('div', { class: 'm-form' },
        h('label', {}, 'Seed', h('span', { class: 'row' }, this.m.seed, h('button', { class: 'btn small', title: 'Roll a truly random seed', onclick: () => { this.m.seed.value = AS.randomSeed(); } }, '🎲'))),
        h('label', {}, 'Biome', this.m.biome),
        h('label', {}, 'Ant species', this.m.species),
        h('label', {}, 'Start', this.m.start),
        h('label', {}, 'Season', this.m.season),
        h('button', { class: 'btn big', onclick: () => this.newWorld() }, '🌍 Generate world'));
      this.m.root = h('div', { id: 'menu', class: 'hidden' },
        h('div', { class: 'm-card' },
          h('div', { class: 'm-title' }, 'ANT COLONY'),
          h('div', { class: 'm-sub' }, 'a living ant farm — random worlds, real physics, true randomness'),
          this.m.cont,
          this.m.here,
          h('details', { class: 'm-new' }, h('summary', {}, 'New world settings'), form),
          h('div', { class: 'row center' },
            h('button', { class: 'btn small', onclick: () => this.importFile() }, '⬆ Import save'),
            this.m.close = h('button', { class: 'btn small', onclick: () => this.hideMenu() }, 'Back to game (Esc)')),
          h('div', { class: 'm-foot' }, 'Tip: press H in game to hide the HUD for clean recordings.')));
      document.body.append(this.m.root);
    }

    async showMenu() {
      this.menuOpen = true;
      this.m.root.classList.remove('hidden');
      this.ui.setHidden(true);
      this.m.close.style.display = this.demo ? 'none' : '';
      const sim = this.sim;
      this.m.here.innerHTML = '';
      if (this.demo && sim) {
        this.m.here.append(h('button', { class: 'btn big primary', onclick: () => this.start(this.sim, false) },
          `▶ Play this world`), h('div', { class: 'm-info' }, `${sim.biome.name} · ${sim.species.name} · seed ${sim.seed}`),
        h('button', { class: 'btn small', onclick: () => { this.start(new AS.Sim({}), true); this.showMenu(); } }, '🎲 Roll another random world'));
      }
      this.m.cont.innerHTML = '';
      try {
        const info = await AS.Save.info();
        if (info) {
          this.m.cont.append(h('button', { class: 'btn big', onclick: () => this.continueSave() }, '⟲ Continue saved colony'),
            h('div', { class: 'm-info' }, `Day ${info.day} · ${info.ants} ants · ${info.species} · ${info.biome}`));
        }
      } catch (e) { /* no saves */ }
    }
    hideMenu() {
      if (!this.sim) return;
      this.menuOpen = false;
      this.m.root.classList.add('hidden');
      this.ui.setHidden(false);
    }

    newWorld() {
      const opts = {
        seed: this.m.seed.value.trim() || undefined,
        biome: this.m.biome.value || undefined,
        species: this.m.species.value || undefined,
        start: this.m.start.value,
      };
      if (this.m.season.value !== '') opts.startSeason = +this.m.season.value;
      this.m.root.classList.add('busy');
      setTimeout(() => {
        try { this.start(new AS.Sim(opts), false); }
        catch (e) { console.error(e); this.ui.notice('World generation failed: ' + e.message, 'bad'); }
        this.m.root.classList.remove('busy');
      }, 30);
    }

    async continueSave() {
      this.m.root.classList.add('busy');
      try {
        const sim = await AS.Save.load();
        if (sim) { this.start(sim, false); this.ui.notice('Welcome back to your colony.', 'good'); }
      } catch (e) {
        console.error(e);
        this.ui.notice('Could not load the save: ' + e.message, 'bad');
      }
      this.m.root.classList.remove('busy');
    }

    importFile() {
      const inp = h('input', { type: 'file', accept: '.antsave' });
      inp.addEventListener('change', async () => {
        const f = inp.files[0];
        if (!f) return;
        try {
          const sim = await AS.Save.unpack(new Uint8Array(await f.arrayBuffer()));
          this.start(sim, false);
          this.ui.notice('Save file imported.', 'good');
        } catch (e) { this.ui.notice('That file could not be read: ' + e.message, 'bad'); }
      });
      inp.click();
    }
  }

  window.addEventListener('DOMContentLoaded', () => { AS.game = new Game(); });
  if (document.readyState !== 'loading') AS.game = new Game();
})(window.AS);
