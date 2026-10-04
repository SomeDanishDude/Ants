'use strict';
// HUD, toolbar, side panel, banners, notifications, inspector and menus (plain DOM).
(function (AS) {
  const $ = (sel, root = document) => root.querySelector(sel);
  const h = (tag, attrs = {}, ...kids) => {
    const el = document.createElement(tag);
    for (const k in attrs) {
      if (k === 'class') el.className = attrs[k];
      else if (k === 'html') el.innerHTML = attrs[k];
      else if (k.startsWith('on')) el.addEventListener(k.slice(2), attrs[k]);
      else el.setAttribute(k, attrs[k]);
    }
    for (const c of kids) if (c != null) el.append(c.nodeType ? c : document.createTextNode(c));
    return el;
  };
  AS.h = h;

  const WEATHER_ICON = { clear: '☀', partly: '⛅', overcast: '☁', drizzle: '🌦', rain: '🌧', storm: '⛈', deluge: '🌊', fog: '🌫', heat: '🔥', windy: '🌬' };

  AS.TOOLS = [
    { id: 'inspect', key: 'I', icon: '🔍', name: 'Inspect', group: 'look', tip: 'Click an ant, creature or soil to inspect it. Drag to pan.' },
    { id: 'plan', key: 'B', icon: '⛏', name: 'Dig tunnel', group: 'colony', brush: true, tip: 'Paint tunnels for the workers to dig.' },
    { id: 'chamber', key: 'C', icon: '⬭', name: 'Chamber', group: 'colony', tip: 'Place a chamber for the workers to dig. Connect it with a tunnel.' },
    { id: 'unplan', key: 'X', icon: '✖', name: 'Cancel plan', group: 'colony', brush: true, tip: 'Remove planned tunnels / your chambers.' },
    { id: 'water', key: 'G', icon: '💧', name: 'Water', group: 'god', brush: true, tip: 'Pour water.' },
    { id: 'food', key: 'F', icon: '🍓', name: 'Food', group: 'god', brush: true, tip: 'Drop food.' },
    { id: 'soil', key: 'N', icon: '⏳', name: 'Soil', group: 'god', brush: true, tip: 'Drop loose soil or paint solid ground.' },
    { id: 'rock', key: 'K', icon: '🪨', name: 'Rock', group: 'god', brush: true, tip: 'Paint solid rock.' },
    { id: 'erase', key: 'E', icon: '🕳', name: 'Excavate', group: 'god', brush: true, tip: 'Remove anything instantly (god-sized shovel).' },
    { id: 'creature', key: 'Z', icon: '🕷', name: 'Creature', group: 'god', tip: 'Release an animal.' },
    { id: 'lightning', key: 'L', icon: '⚡', name: 'Lightning', group: 'god', tip: 'Strike the ground with lightning.' },
  ];

  class UI {
    constructor(game) {
      this.game = game;
      this.root = $('#ui');
      this.tool = 'inspect';
      this.brush = 3;
      this.opts = { food: AS.FOOD.SEED, soil: AS.M.SAND, soilMode: 'loose', creature: 'spider', chamber: 'brood', chamberSize: 1 };
      this.panelTab = 'colony';
      this.notices = [];
      this.hidden = false;
      this.build();
      AS.bus.on('notice', (n) => this.notice(n.text, n.kind));
      AS.bus.on('story', (e) => {
        const g = this.game;
        if (!g.sim || g.demo || e === undefined) return;
        this.notice(e.text, e.kind, e);
        // big moments: slow the clock down so you don't miss them
        if (e.major && g.slowOnEvents && g.speed > 4) {
          g.setSpeed(2);
          this.notice('⏱ Slowed to 2× for a big event (turn off in Panel → Game).', 'info');
        }
        if (this.panelTab === 'story' && !this.el.panel.classList.contains('hidden')) this.renderPanel(true);
      });
      AS.bus.on('banner', (b) => this.banner(b.text, b.sub, b.kind));
      AS.bus.on('storm-warning', (d) => {
        const snow = this.game.sim && this.game.sim.weather.precipSnow;
        this.banner(snow ? 'A BLIZZARD IS COMING' : d.state === 'deluge' ? 'A DELUGE IS COMING' : 'A STORM IS COMING',
          d.state === 'deluge' ? 'Torrential rain is on its way. Tunnels may flood.' : 'Dark clouds are gathering on the horizon.', 'warn');
      });
      AS.bus.on('weather', (d) => {
        const s = this.game.sim;
        if (!s) return;
        if (d.state === 'deluge' || d.state === 'storm') this.notice(`${s.weather.label()} has begun.`, 'bad');
        else if (d.prev === 'storm' || d.prev === 'deluge') this.notice('The storm is passing.', 'info');
      });
      AS.bus.on('season', (s) => this.banner(s.toUpperCase() + ' ARRIVES', null, 'info'));
    }

    // ---- construction --------------------------------------------------------------------
    build() {
      const r = this.root;
      r.innerHTML = '';
      this.hud = h('div', { id: 'hud' });
      r.append(this.hud);

      // colony card (ants.sim style)
      this.el = {};
      const cc = h('div', { class: 'card colony', id: 'colonyCard', title: 'Open the colony panel (Tab)', onclick: () => this.togglePanel('colony') },
        h('div', { class: 'cc-top' }, h('span', { class: 'cc-label' }, 'COLONY'), this.el.day = h('span', { class: 'cc-day' }, 'Day 1')),
        this.el.line = h('div', { class: 'cc-line' }, '0 ANTS · 0 BROOD · 0% NEST'),
        h('div', { class: 'cc-bar' }, this.el.bar = h('div', { class: 'cc-fill' })),
        this.el.sub = h('div', { class: 'cc-sub' }, ''));
      this.hud.append(cc);

      // clock / weather / speed
      const speeds = [0, 1, 2, 4, 8, 16, 32];
      this.el.speedBtns = speeds.map((s) => h('button', { class: 'spd', title: s ? `${s}x speed (${speeds.indexOf(s)})` : 'Pause (Space)', onclick: () => this.game.setSpeed(s) }, s ? s + '×' : '❚❚'));
      const ck = h('div', { class: 'card clock' },
        h('div', { class: 'ck-row' }, this.el.clock = h('span', { class: 'ck-time' }, '07:00'), this.el.season = h('span', { class: 'ck-season' }, 'Spring')),
        this.el.weather = h('div', { class: 'ck-weather' }, ''),
        h('div', { class: 'ck-speed' }, ...this.el.speedBtns),
        h('div', { class: 'ck-speed ck-tools' },
          this.el.dirBtn = h('button', { class: 'spd wide', title: 'Director camera: automatically follows the most interesting thing happening (O)', onclick: () => this.toggleDirector() }, '🎥 Director'),
          this.el.roleBtn = h('button', { class: 'spd wide', title: 'Ant roles: colored markers / full colour / off (R)', onclick: () => this.cycleRoles() }, '🏷 Roles: pips')));
      this.hud.append(ck);
      this.el.scout = h('div', { class: 'badge scout' }, 'SCOUT · OUT');
      this.hud.append(this.el.scout);
      this.el.director = h('div', { class: 'badge director' }, '');
      this.hud.append(this.el.director);
      this.el.legend = h('div', { id: 'legend', class: 'card', title: 'Click to change how roles are shown (R)', onclick: () => this.cycleRoles() });
      this.hud.append(this.el.legend);

      this.el.log = h('div', { id: 'log' });
      this.hud.append(this.el.log);

      this.el.banner = h('div', { id: 'banner' }, h('div', { class: 'sign' }, this.el.bannerT = h('div', { class: 'bt' }), h('div', { class: 'bl' }), this.el.bannerS = h('div', { class: 'bs' })));
      r.append(this.el.banner);

      // toolbar
      const tb = h('div', { id: 'toolbar' });
      let lastGroup = null;
      this.el.toolBtns = {};
      for (const t of AS.TOOLS) {
        if (t.group !== lastGroup) {
          if (lastGroup) tb.append(h('div', { class: 'tb-sep' }));
          tb.append(h('div', { class: 'tb-group' }, { look: 'LOOK', colony: 'MANAGE', god: 'GOD' }[t.group]));
          lastGroup = t.group;
        }
        const b = h('button', { class: 'tool', title: `${t.name} (${t.key}) — ${t.tip}`, onclick: () => this.setTool(t.id) },
          h('span', { class: 'ti' }, t.icon), h('span', { class: 'tn' }, t.name), h('span', { class: 'tk' }, t.key));
        this.el.toolBtns[t.id] = b;
        tb.append(b);
      }
      tb.append(h('div', { class: 'tb-sep' }));
      tb.append(h('button', { class: 'tool panelbtn', title: 'Colony & world panel (Tab)', onclick: () => this.togglePanel() }, h('span', { class: 'ti' }, '☰'), h('span', { class: 'tn' }, 'Panel'), h('span', { class: 'tk' }, 'Tab')));
      this.hud.append(tb);
      this.el.toolOpts = h('div', { id: 'toolOpts' });
      this.hud.append(this.el.toolOpts);

      // inspector & tooltip
      this.el.tip = h('div', { id: 'tooltip' });
      r.append(this.el.tip);
      this.el.inspect = h('div', { id: 'inspect', class: 'card hidden' });
      this.hud.append(this.el.inspect);

      // side panel
      this.el.panel = h('div', { id: 'panel', class: 'hidden' });
      this.hud.append(this.el.panel);

      this.el.fps = h('div', { id: 'fps' });
      this.hud.append(this.el.fps);
      this.setTool('inspect');
    }

    // ---- tools ---------------------------------------------------------------------------
    setTool(id) {
      this.tool = id;
      for (const k in this.el.toolBtns) this.el.toolBtns[k].classList.toggle('on', k === id);
      const t = AS.TOOLS.find((x) => x.id === id);
      const o = this.el.toolOpts;
      o.innerHTML = '';
      const r = this.game.renderer;
      if (r) r.show.plan = id === 'plan' || id === 'unplan' || id === 'chamber' || this.planLocked;
      const chips = (label, list, key) => {
        o.append(h('span', { class: 'lbl' }, label));
        for (const [v, name] of list) {
          o.append(h('button', { class: 'chip' + (this.opts[key] === v ? ' on' : ''), onclick: () => { this.opts[key] = v; this.setTool(id); } }, name));
        }
      };
      if (t.brush) {
        o.append(h('span', { class: 'lbl' }, 'Brush'));
        const inp = h('input', { type: 'range', min: 1, max: 14, value: this.brush });
        inp.addEventListener('input', () => { this.brush = +inp.value; sz.textContent = this.brush; });
        const sz = h('span', { class: 'val' }, String(this.brush));
        o.append(inp, sz);
      }
      if (id === 'food') chips('Type', [[AS.FOOD.SEED, 'Seeds'], [AS.FOOD.BERRY, 'Fruit'], [AS.FOOD.INSECT, 'Insect'], [AS.FOOD.HONEY, 'Honeydew'], [AS.FOOD.GRAIN, 'Grain']], 'food');
      if (id === 'soil') {
        chips('Soil', [[AS.M.SAND, 'Sand'], [AS.M.LOAM, 'Loam'], [AS.M.TOPSOIL, 'Topsoil'], [AS.M.CLAY, 'Clay'], [AS.M.GRAVEL, 'Gravel'], [AS.M.SNOW, 'Snow']], 'soil');
        chips('Mode', [['loose', 'Loose (falls)'], ['solid', 'Solid']], 'soilMode');
      }
      if (id === 'creature') chips('Animal', [['spider', '🕷 Spider'], ['centipede', '🐛 Centipede'], ['raider', '⚔ Raid'], ['mole', '🦔 Mole'], ['bird', '🐦 Bird'], ['worm', '🪱 Worms']], 'creature');
      if (id === 'chamber') {
        chips('Type', [['brood', 'Nursery'], ['food', 'Granary'], ['rest', 'Gallery'], ['midden', 'Midden'], ['queen', 'Royal']], 'chamber');
        chips('Size', [[0, 'S'], [1, 'M'], [2, 'L']], 'chamberSize');
      }
      if (id === 'plan' || id === 'unplan' || id === 'chamber') {
        o.append(h('span', { class: 'hint' }, 'Workers dig planned cells that touch existing tunnels.'));
      }
      o.classList.toggle('hidden', !o.childNodes.length);
    }

    // ---- notices & banners --------------------------------------------------------------
    notice(text, kind = 'info', ev = null) {
      const el = h('div', { class: 'note ' + kind });
      if (ev && ev.icon) el.append(h('span', { class: 'ni' }, ev.icon));
      el.append(h('span', {}, text));
      if (ev && ev.x !== undefined) {
        el.classList.add('loc');
        el.title = 'Click to look';
        el.append(h('span', { class: 'go' }, '📍'));
        el.addEventListener('click', () => this.lookAt(ev.x, ev.y));
      }
      this.el.log.prepend(el);
      const kids = this.el.log.children;
      while (kids.length > 7) kids[kids.length - 1].remove();
      setTimeout(() => el.classList.add('fade'), 11000);
      setTimeout(() => el.remove(), 13000);
    }
    toggleDirector() {
      const on = this.game.director.toggle();
      this.notice(on ? '🎥 Director camera on: it will follow whatever is most interesting. Pan or press O to stop.' : '🎥 Director camera off.', 'info');
    }
    cycleRoles() {
      const r = this.game.renderer;
      const order = ['pips', 'tint', 'off'];
      r.show.roles = order[(order.indexOf(r.show.roles) + 1) % order.length];
      this.updateLegend(true);
    }
    updateLegend(force) {
      const sim = this.game.sim, r = this.game.renderer, el = this.el.legend;
      const mode = r.show.roles;
      this.el.roleBtn.textContent = '🏷 Roles: ' + { pips: 'pips', tint: 'colour', off: 'off' }[mode];
      if (mode === 'off' || !sim) { el.classList.add('hidden'); return; }
      el.classList.remove('hidden');
      const counts = {};
      for (const a of sim.colony.ants) if (a.alive) { const k = AS.roleOf(a); counts[k] = (counts[k] || 0) + 1; }
      el.innerHTML = '';
      el.append(h('div', { class: 'lg-title' }, mode === 'tint' ? 'ROLES · colour view' : 'ROLES'));
      for (const k of ['queen', 'nurse', 'dig', 'forage', 'scout', 'trash', 'defend', 'soldier', 'alate', 'rest']) {
        if (!counts[k] && k !== 'queen') continue;
        const ro = AS.ROLES[k];
        el.append(h('div', { class: 'lg-row' }, h('i', { style: `background:${ro.color}` }), ro.name, h('b', {}, String(counts[k] || 0))));
      }
    }

    // jump the camera to a world position and flash a ring there
    lookAt(x, y) {
      const r = this.game.renderer;
      if (this.game.director && this.game.director.on) this.game.director.toggle(false);
      r.follow = null;
      r.cam.x = x; r.cam.y = y;
      if (r.cam.zoom < 4) r.cam.zoom = 4;
      r.clampCam();
      r.effects.push({ k: 'ring', x, y, t: 40, T: 40, r0: 4, c: 'rgba(255,225,140,0.9)' });
    }

    banner(text, sub, kind = 'info') {
      const b = this.el.banner;
      this.el.bannerT.textContent = text;
      this.el.bannerS.textContent = sub || '';
      b.className = 'show ' + kind;
      clearTimeout(this.bannerTimer);
      this.bannerTimer = setTimeout(() => { b.className = kind; }, 4200);
    }

    // ---- per-frame HUD refresh (throttled) -----------------------------------------------------
    update(fps) {
      const sim = this.game.sim;
      if (!sim) return;
      const col = sim.colony, nest = sim.nest, t = sim.time, w = sim.weather;
      const alive = col.ants.filter((a) => a.alive);
      const pop = alive.length;
      const brood = col.brood.filter((b) => b.alive).length;
      const flight = col.flightActive ? ' · Flight' : '';
      this.el.day.textContent = `Day ${sim.dayNumber} · ${AS.SEASONS[t.season]}${flight}`;
      this.el.line.textContent = `${pop} ANTS · ${brood} BROOD · ${Math.round(nest.pct * 100)}% NEST`;
      this.el.bar.style.width = Math.round(nest.pct * 100) + '%';
      const q = col.queen;
      const qs = !q ? '<b class="bad">No queen</b>' : q.hp < q.maxHp * 0.5 ? '<b class="bad">Queen hurt</b>' : 'Queen ♛';
      const starving = col.starving > 0.2 ? ' · <b class="bad">Starving!</b>' : '';
      this.el.sub.innerHTML = `${sim.species.name} · Food ${col.foodUnits}${starving} · ${qs}`;
      this.el.clock.textContent = t.clock();
      this.el.season.textContent = `${AS.SEASONS[t.season]}, Year ${t.year + 1}`;
      const icon = w.precipSnow && w.rain > 0.02 ? '🌨' : (WEATHER_ICON[w.state] || '☀');
      this.el.weather.textContent = `${icon} ${w.label()} · ${Math.round(w.temp)}°C`;
      const scouts = alive.some((a) => a.task === 'scout' && sim.world.bg[a.y * sim.world.W + a.x] === 0);
      this.el.scout.classList.toggle('show', scouts);
      this.el.speedBtns.forEach((b, k) => b.classList.toggle('on', [0, 1, 2, 4, 8, 16, 32][k] === this.game.speed));
      this.el.fps.textContent = this.game.showFps ? `${fps} fps · ${this.game.tps} tps` : '';
      this.updateLegend();
      const d = this.game.director;
      this.el.dirBtn.classList.toggle('on', d.on);
      this.el.director.textContent = d.on && d.reason ? '🎥 ' + d.reason : '';
      this.el.director.classList.toggle('show', d.on && !!d.reason);
      if (!this.el.panel.classList.contains('hidden')) this.renderPanel(false);
      this.updateInspect();
      const season = t.season;
      if (this.lastSeason !== undefined && season !== this.lastSeason) AS.bus.emit('season', AS.SEASONS[season]);
      this.lastSeason = season;
    }

    // ---- hover tooltip & inspector ---------------------------------------------------------------
    hover(sx, sy, wx, wy) {
      const sim = this.game.sim, tip = this.el.tip;
      if (!sim || this.hidden) { tip.style.display = 'none'; return; }
      const x = Math.floor(wx), y = Math.floor(wy);
      const txt = this.describe(x, y, true);
      if (!txt) { tip.style.display = 'none'; return; }
      tip.innerHTML = txt;
      tip.style.display = 'block';
      tip.style.left = Math.min(window.innerWidth - tip.offsetWidth - 8, sx + 16) + 'px';
      tip.style.top = Math.min(window.innerHeight - tip.offsetHeight - 8, sy + 14) + 'px';
    }
    describe(x, y, short) {
      const sim = this.game.sim, w = sim.world;
      if (!w.inb(x, y)) return '';
      const a = sim.colony.antAt(x, y, 2.5);
      if (a) return this.antText(a, short);
      const c = sim.creatures.at(x, y, 5);
      if (c) return `<b>${AS.CREATURES[c.type].name}</b><br>Health ${Math.max(0, Math.round(c.hp / c.maxHp * 100))}%`;
      const b = sim.colony.broodNear(x, y, 1.5);
      if (b) return `<b>${AS.STAGE_NAMES[b.stage]}</b> (${b.caste})<br>${b.stage === 1 ? `Meals ${b.meals}${b.hungry ? ' · hungry' : ''}` : `${Math.round(b.age * 10) / 10} days in stage`}`;
      const i = y * w.W + x, m = w.mat[i];
      const depth = y - w.surf[x];
      let name = AS.MAT_NAMES[m];
      if (m === AS.M.AIR) name = w.bg[i] ? 'Tunnel' : 'Air';
      if (m === AS.M.FOOD) name = AS.FOOD_NAMES[w.sub[i]] || 'Food';
      if (m === AS.M.LOOSE) name = 'Loose ' + AS.MAT_NAMES[w.sub[i]].toLowerCase();
      const ch = sim.nest.chamberAt(x, y);
      let s = `<b>${name}</b>`;
      if (ch) s += ` · ${AS.CHAMBER_TYPES[ch.type].name}`;
      if (AS.MP.moistHold[m]) s += `<br>Moisture ${Math.round(w.moist[i] / 2.55)}%`;
      if (depth > 0) s += `<br>Depth ${(depth / 10).toFixed(1)} cm · ${Math.round(sim.weather.tempAt(depth))}°C`;
      if (w.flags[i] & AS.FLAG.PLAN && AS.MP.solid[m]) s += '<br><i>Planned for digging</i>';
      if (!short && depth > 0 && y > w.waterTable - sim.physics.seasonalWT) s += '<br><i>Below the water table</i>';
      return s;
    }
    antText(a, short) {
      const task = { dig: 'Digger', forage: 'Forager', scout: 'Scout', nurse: 'Nurse', trash: 'Cleaner', defend: 'Defender', rest: 'Resting', queen: 'Laying eggs', flight: 'Nuptial flight', idle: 'Idle' }[a.task] || a.task;
      const carry = ['', 'soil', 'food', 'brood', 'trash'][a.carry];
      let s = `<b>${a.label}</b> · ${task}<br>${(a.age).toFixed(1)} days old${a.callow > 0 ? ' (callow)' : ''}`;
      if (carry) s += `<br>Carrying ${carry === 'food' ? (AS.FOOD_NAMES[a.carrySub] || 'food').toLowerCase() : carry}`;
      if (!short) s += `<br>Health ${Math.round(a.hp / a.maxHp * 100)}%${a.drown > 0 ? ' · <b class="bad">drowning</b>' : ''}`;
      return s;
    }
    select(x, y) {
      const sim = this.game.sim;
      const a = sim.colony.antAt(x, y, 3);
      const c = a ? null : sim.creatures.at(x, y, 6);
      sim.selected = a || c || null;
      if (!sim.selected) { this.game.renderer.follow = null; }
      this.updateInspect(true);
    }
    updateInspect() {
      const sim = this.game.sim, el = this.el.inspect;
      const s = sim && sim.selected;
      if (!s || !s.alive) { el.classList.add('hidden'); if (sim) sim.selected = null; return; }
      el.classList.remove('hidden');
      const isAnt = !!s.caste;
      const following = this.game.renderer.follow === s;
      if (!this.inspectBuilt || this.inspectFor !== s) {
        this.inspectFor = s;
        el.innerHTML = '';
        this.el.inspBody = h('div', { class: 'ins-body' });
        el.append(h('div', { class: 'ins-head' }, isAnt ? 'ANT' : 'CREATURE',
          h('button', { class: 'x', onclick: () => { sim.selected = null; this.game.renderer.follow = null; this.updateInspect(); } }, '×')), this.el.inspBody,
          this.el.followBtn = h('button', { class: 'btn small', onclick: () => { const r = this.game.renderer; r.follow = r.follow === s ? null : s; } }, 'Follow (V)'));
        this.inspectBuilt = true;
      }
      this.el.inspBody.innerHTML = isAnt ? this.antText(s, false) : `<b>${AS.CREATURES[s.type].name}</b><br>Health ${Math.max(0, Math.round(s.hp / s.maxHp * 100))}%<br>${s.state}`;
      this.el.followBtn.textContent = following ? 'Stop following' : 'Follow (V)';
    }

    // ---- side panel -------------------------------------------------------------------------------
    togglePanel(tab) {
      const p = this.el.panel;
      if (tab && p.classList.contains('hidden')) { this.panelTab = tab; p.classList.remove('hidden'); }
      else if (tab && tab !== this.panelTab) this.panelTab = tab;
      else p.classList.toggle('hidden');
      if (!p.classList.contains('hidden')) this.renderPanel(true);
    }

    renderPanel(full) {
      const sim = this.game.sim, p = this.el.panel;
      if (!sim) return;
      const now = performance.now();
      if (!full && now - (this.lastPanel || 0) < 500) return;
      this.lastPanel = now;
      // keep interactive tabs stable while the user is dragging a slider
      if (!full && (this.panelTab === 'manage' || this.panelTab === 'game' || this.panelTab === 'story')) { this.refreshManage(); return; }
      const tabs = [['colony', 'Colony'], ['story', 'Story'], ['manage', 'Manage'], ['upgrades', 'Upgrades'], ['world', 'World'], ['game', 'Game']];
      p.innerHTML = '';
      p.append(h('div', { class: 'tabs' }, ...tabs.map(([id, n]) => h('button', { class: 'tab' + (this.panelTab === id ? ' on' : ''), onclick: () => { this.panelTab = id; this.renderPanel(true); } }, n)),
        h('button', { class: 'tab x', onclick: () => this.togglePanel() }, '×')));
      const body = h('div', { class: 'pbody' });
      p.append(body);
      this['tab_' + this.panelTab](body, sim);
    }

    tab_colony(body, sim) {
      const col = sim.colony, nest = sim.nest;
      const alive = col.ants.filter((a) => a.alive);
      const by = (k) => alive.filter((a) => a.caste === k).length;
      const stages = [0, 1, 2].map((s) => col.brood.filter((b) => b.alive && b.stage === s).length);
      const tc = col.taskCounts || {};
      body.append(h('h3', {}, sim.species.name), h('div', { class: 'muted' }, sim.species.latin + ' — ' + sim.species.blurb));
      body.append(this.statGrid([
        ['Workers', by('worker')], ['Soldiers', by('soldier')], ['Queen', col.queen ? `${Math.round(col.queen.hp / col.queen.maxHp * 100)}% hp` : 'none'],
        ['Winged', by('male') + by('princess')], ['Eggs', stages[0]], ['Larvae', stages[1]], ['Pupae', stages[2]],
        ['Food stored', `${col.foodUnits} (${col.foodCells.length} items)`], ['Hungry larvae', col.hungryLarvae],
        ['Chambers', nest.chambers.length], ['Entrances', nest.entrances.length], ['Nest depth', `${(nest.maxDepth / 10).toFixed(1)} cm`],
        ['Born', col.stats.born], ['Died', col.stats.died], ['Peak population', col.stats.peak], ['Food brought in', col.stats.foodIn],
      ]));
      body.append(h('h4', {}, 'Who does what'));
      const total = Object.values(tc).reduce((a, b) => a + b, 0) || 1;
      const colors = { nurse: '#e9dcb8', dig: '#a0764c', forage: '#6d9a4a', scout: '#9bc36b', trash: '#8a8f6a', defend: '#b5473a', rest: '#c9bfae' };
      const bar = h('div', { class: 'taskbar' });
      const legend = h('div', { class: 'legend' });
      for (const k of ['nurse', 'dig', 'trash', 'defend', 'scout', 'forage', 'rest']) {
        if (!tc[k]) continue;
        bar.append(h('div', { style: `width:${tc[k] / total * 100}%;background:${colors[k]}`, title: `${k}: ${tc[k]}` }));
        legend.append(h('span', {}, h('i', { style: `background:${colors[k]}` }), `${k} ${tc[k]}`));
      }
      body.append(bar, legend);
      body.append(h('h4', {}, 'History'));
      const cv = h('canvas', { width: 300, height: 110, class: 'graph' });
      body.append(cv);
      this.drawGraph(cv, col.history.concat([{ day: sim.dayNumber, ants: alive.length, brood: col.brood.filter((b) => b.alive).length, food: col.foodUnits }]));
      body.append(h('div', { class: 'legend' }, h('span', {}, h('i', { style: 'background:#3b3026' }), 'ants'), h('span', {}, h('i', { style: 'background:#d8c69a' }), 'brood'), h('span', {}, h('i', { style: 'background:#6d9a4a' }), 'food')));
      const causes = Object.entries(col.stats.causes).sort((a, b) => b[1] - a[1]).slice(0, 8);
      if (causes.length) {
        body.append(h('h4', {}, 'Causes of death'));
        body.append(this.statGrid(causes.map(([k, v]) => [k, v])));
      }
    }

    tab_story(body, sim) {
      const list = sim.chronicle || [];
      body.append(h('h3', {}, 'Colony chronicle'),
        h('div', { class: 'muted' }, `Everything notable that has happened in this world. Click an entry with 📍 to look at it. ${list.length} entries.`));
      const filt = this.storyFilter || 'all';
      const fb = h('div', { class: 'row wrap' });
      for (const [k, n] of [['all', 'All'], ['bad', 'Dangers'], ['good', 'Triumphs'], ['major', 'Big moments']]) {
        fb.append(h('button', { class: 'btn small' + (filt === k ? ' on' : ''), onclick: () => { this.storyFilter = k; this.renderPanel(true); } }, n));
      }
      body.append(fb);
      const box = h('div', { class: 'chron' });
      let lastDay = null;
      for (let k = list.length - 1; k >= 0; k--) {
        const e = list[k];
        if (filt === 'bad' && e.kind !== 'bad') continue;
        if (filt === 'good' && e.kind !== 'good') continue;
        if (filt === 'major' && !e.major) continue;
        if (e.day !== lastDay) { box.append(h('div', { class: 'ch-day' }, `Day ${e.day}`)); lastDay = e.day; }
        const row = h('div', { class: 'ch-row ' + e.kind + (e.major ? ' major' : '') + (e.x !== undefined ? ' loc' : '') },
          h('span', { class: 'ch-t' }, e.clock), h('span', { class: 'ch-i' }, e.icon || '•'), h('span', { class: 'ch-x' }, e.text),
          e.x !== undefined ? h('span', { class: 'go' }, '📍') : null);
        if (e.x !== undefined) row.addEventListener('click', () => this.lookAt(e.x, e.y));
        box.append(row);
      }
      if (!box.childNodes.length) box.append(h('div', { class: 'muted' }, 'Nothing yet. Give it time!'));
      body.append(box);
    }

    tab_manage(body, sim) {
      const col = sim.colony, nest = sim.nest;
      body.append(h('h3', {}, 'Colony priorities'), h('div', { class: 'muted' }, 'Ants pick jobs by age (young nurse, older dig, oldest forage). Shift the balance here.'));
      this.manageInputs = {};
      const slider = (label, key, obj, min, max, step, fmt) => {
        const val = h('span', { class: 'val' }, fmt(obj[key]));
        const inp = h('input', { type: 'range', min, max, step, value: obj[key] });
        inp.addEventListener('input', () => { obj[key] = +inp.value; val.textContent = fmt(obj[key]); });
        body.append(h('div', { class: 'slider' }, h('label', {}, label), inp, val));
      };
      const pct = (v) => Math.round(v * 100) + '%';
      slider('Foraging', 'forage', col.priority, 0, 2, 0.05, pct);
      slider('Digging', 'dig', col.priority, 0, 2, 0.05, pct);
      slider('Nursing', 'nurse', col.priority, 0, 2, 0.05, pct);
      if (col.has('soldiers')) slider('Soldier share of new ants', 'soldierRatio', col, 0, 0.5, 0.01, pct);
      body.append(h('h3', {}, 'Nest plan'));
      const auto = h('input', { type: 'checkbox' });
      auto.checked = nest.autoPlan;
      auto.addEventListener('change', () => { nest.autoPlan = auto.checked; });
      body.append(h('label', { class: 'check' }, auto, ' Let the colony plan its own expansions'));
      body.append(h('div', { class: 'row' },
        h('button', { class: 'btn', onclick: () => { nest.lastExpand = -1; nest.pct = 1; nest.autoExpand(); this.notice('The colony plans a new expansion.'); } }, 'Expand now'),
        h('button', { class: 'btn', onclick: () => { this.game.renderer.show.plan = !this.game.renderer.show.plan; this.planLocked = this.game.renderer.show.plan; } }, 'Toggle plan view (P)')));
      if (col.has('weatherSense')) {
        body.append(h('div', { class: 'row' }, h('button', { class: 'btn', onclick: () => (nest.plugged ? nest.unplugEntrances() : nest.plugEntrances()) }, nest.plugged ? 'Reopen entrances' : 'Plug entrances now')));
      }
      body.append(h('h3', {}, 'Chambers'));
      const list = h('div', { class: 'chlist' });
      for (const c of nest.chambers) {
        const dug = c.cells.filter((i) => sim.world.mat[i] === AS.M.AIR || sim.world.mat[i] === AS.M.WATER).length;
        const t = AS.CHAMBER_TYPES[c.type];
        list.append(h('div', { class: 'chrow', onclick: () => { const r = this.game.renderer; r.cam.x = c.cx; r.cam.y = c.cy; r.follow = null; } },
          h('span', { class: 'dot', style: `background:${t.color}` }), `${t.name}`, h('span', { class: 'muted' }, ` ${Math.round(dug / c.cells.length * 100)}% dug${c.type === 'food' ? ` · ${c.food} food` : ''}`)));
      }
      body.append(list);
    }
    refreshManage() { /* sliders keep their own state; nothing to refresh live */ }

    tab_upgrades(body, sim) {
      const col = sim.colony;
      body.append(h('h3', {}, 'Colony upgrades'), h('div', { class: 'muted' }, `Paid for with stored food. You have ${col.foodUnits} food and ${col.population} ants.`));
      for (const u of AS.UPGRADES) {
        const owned = col.has(u.id);
        const can = !owned && col.population >= u.pop && col.foodUnits >= u.cost;
        const req = col.population < u.pop ? `Needs ${u.pop} ants` : `${u.cost} food`;
        body.append(h('div', { class: 'upg' + (owned ? ' owned' : '') },
          h('div', { class: 'un' }, u.name, owned ? h('span', { class: 'tag' }, '✓ owned') : null),
          h('div', { class: 'ud' }, u.desc),
          owned ? null : h('button', { class: 'btn' + (can ? '' : ' dis'), onclick: () => { if (col.buy(u.id)) this.renderPanel(true); else this.notice(`Can't afford ${u.name} yet (${req}).`, 'bad'); } }, can ? `Buy · ${u.cost} food` : req)));
      }
    }

    tab_world(body, sim) {
      const w = sim.world, we = sim.weather, ev = sim.events;
      body.append(h('h3', {}, sim.biome.name));
      body.append(this.statGrid([
        ['Seed', sim.seed], ['Climate', sim.biome.climate.snow ? 'Cold winters' : 'Mild winters'],
        ['Water table', `${((w.waterTable - sim.physics.seasonalWT - w.surfBase) / 10).toFixed(1)} cm deep`],
        ['Now', `${we.label()} · ${Math.round(we.temp)}°C`],
        ['Coming', sim.colony.has('weatherSense') ? AS.WEATHER_STATES[we.next].label : '?'],
        ['Dry spell', `${we.droughtDays.toFixed(1)} days`], ['Cave-ins so far', sim.physics.collapses],
      ]));
      body.append(h('h4', {}, 'Weather (god)'));
      const wb = h('div', { class: 'row wrap' });
      for (const [s, n] of [['clear', '☀ Clear'], ['overcast', '☁ Cloudy'], ['rain', '🌧 Rain'], ['storm', '⛈ Storm'], ['deluge', '🌊 Deluge'], ['fog', '🌫 Fog'], ['heat', '🔥 Heat'], ['windy', '🌬 Wind']]) {
        wb.append(h('button', { class: 'btn small', onclick: () => { sim.weather.force(s); this.notice(`You summon: ${AS.WEATHER_STATES[s].label}.`); } }, n));
      }
      wb.append(h('button', { class: 'btn small', onclick: () => { sim.events.shiftTarget = -18; sim.events.shiftDays = 1; sim.weather.force('overcast', 0.05); sim.weather.next = 'rain'; this.notice('A bitter cold descends. Snow is coming.'); } }, '🌨 Snow'));
      body.append(wb);
      body.append(h('h4', {}, 'Events (god)'));
      const eb = h('div', { class: 'row wrap' });
      for (const [id, n] of [['deadInsect', '🪲 Dead insect'], ['fruitfall', '🍎 Fruit fall'], ['mast', '🌰 Mast year'], ['drought', '🏜 Drought'], ['heatwave', '🔥 Heatwave'], ['coldSnap', '❄ Cold snap'], ['cloudburst', '🌊 Cloudburst'], ['worms', '🪱 Worms'], ['raid', '⚔ Raid'], ['mole', '🦔 Mole']]) {
        eb.append(h('button', { class: 'btn small', onclick: () => ev.trigger(id) }, n));
      }
      body.append(eb);
      const tog = h('input', { type: 'checkbox' });
      tog.checked = ev.enabled;
      tog.addEventListener('change', () => { ev.enabled = tog.checked; });
      body.append(h('label', { class: 'check' }, tog, ' Random events (true RNG) are on'));
      body.append(h('h4', {}, 'Views'));
      const r = this.game.renderer;
      const vb = h('div', { class: 'row wrap' });
      for (const [k, n] of [['plan', 'Plan (P)'], ['moisture', 'Moisture (M)'], ['pher', 'Trails (T)']]) {
        vb.append(h('button', { class: 'btn small' + (r.show[k] ? ' on' : ''), onclick: () => { r.show[k] = !r.show[k]; if (k === 'plan') this.planLocked = r.show.plan; this.renderPanel(true); } }, n));
      }
      body.append(vb);
    }

    tab_game(body, sim) {
      const g = this.game;
      body.append(h('h3', {}, 'Game'));
      body.append(h('div', { class: 'row wrap' },
        h('button', { class: 'btn', onclick: async () => { await AS.Save.save(sim); this.notice('Game saved.', 'good'); } }, '💾 Save now'),
        h('button', { class: 'btn', onclick: () => AS.Save.exportFile(sim) }, '⬇ Export save file'),
        h('button', { class: 'btn', onclick: () => g.importFile() }, '⬆ Import save file'),
        h('button', { class: 'btn', onclick: () => g.showMenu() }, '🌍 New world / menu')));
      body.append(h('div', { class: 'muted' }, 'The game autosaves every two minutes and when you close the window.'));
      const fps = h('input', { type: 'checkbox' });
      fps.checked = g.showFps;
      fps.addEventListener('change', () => { g.showFps = fps.checked; });
      body.append(h('label', { class: 'check' }, fps, ' Show FPS'));
      const slow = h('input', { type: 'checkbox' });
      slow.checked = g.slowOnEvents;
      slow.addEventListener('change', () => { g.slowOnEvents = slow.checked; try { localStorage.setItem('ant:slowOnEvents', slow.checked ? '1' : '0'); } catch (e) { /* ignore */ } });
      body.append(h('label', { class: 'check' }, slow, ' Slow down to 2× when something big happens'));
      body.append(h('h4', {}, 'Controls'));
      body.append(h('div', { class: 'help', html: `
        <b>Pan</b> WASD / arrows / right-drag &nbsp; <b>Zoom</b> wheel / + −<br>
        <b>Pause</b> Space &nbsp; <b>Speed</b> 1–6 &nbsp; <b>Hide HUD</b> H (great for recording)<br>
        <b>Tools</b> I inspect · B dig tunnel · C chamber · X cancel plan<br>
        G water · F food · N soil · K rock · E excavate · Z creature · L lightning<br>
        <b>Views</b> P plan · M moisture · T trails · R roles &nbsp; <b>Follow</b> V &nbsp; <b>Director cam</b> O &nbsp; <b>Panel</b> Tab<br>
        Click any notice with 📍 to jump to where it happened. The <b>Story</b> tab keeps the full chronicle.` }));
    }

    statGrid(rows) {
      const g = h('div', { class: 'grid' });
      for (const [k, v] of rows) g.append(h('span', { class: 'k' }, k), h('span', { class: 'v' }, String(v)));
      return g;
    }

    drawGraph(cv, hist) {
      const g = cv.getContext('2d');
      g.clearRect(0, 0, cv.width, cv.height);
      if (hist.length < 2) { g.fillStyle = '#8a7d6b'; g.font = '12px Georgia'; g.fillText('Data appears after the first day.', 10, 55); return; }
      const maxA = Math.max(10, ...hist.map((d) => Math.max(d.ants, d.brood)));
      const maxF = Math.max(10, ...hist.map((d) => d.food));
      const X = (k) => 4 + (k / (hist.length - 1)) * (cv.width - 8);
      const line = (key, max, col) => {
        g.strokeStyle = col; g.lineWidth = 2; g.beginPath();
        hist.forEach((d, k) => { const y = cv.height - 6 - (d[key] / max) * (cv.height - 14); k ? g.lineTo(X(k), y) : g.moveTo(X(k), y); });
        g.stroke();
      };
      g.strokeStyle = '#e2d6bf'; g.lineWidth = 1;
      for (let k = 1; k < 4; k++) { g.beginPath(); g.moveTo(0, k * cv.height / 4); g.lineTo(cv.width, k * cv.height / 4); g.stroke(); }
      line('food', maxF, '#6d9a4a'); line('brood', maxA, '#d8c69a'); line('ants', maxA, '#3b3026');
      g.fillStyle = '#6b5d4c'; g.font = '10px system-ui'; g.fillText(`max ${maxA} ants`, 6, 12);
    }

    setHidden(v) {
      this.hidden = v;
      this.hud.classList.toggle('hidden', v);
      this.el.tip.style.display = 'none';
    }
  }
  AS.UI = UI;
})(window.AS);
