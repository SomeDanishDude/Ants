'use strict';
// Renderer: sky, sun/moon, clouds, parallax backdrop, the pixel world, entities and weather effects.
(function (AS) {
  const M = AS.M, P = AS.MP, V = AS.VIS;

  const SKY = [
    [0, '#090e22', '#171e3d'],
    [4.4, '#0d1430', '#262a52'],
    [5.4, '#2a2d5c', '#b8706a'],
    [6.6, '#5b7db6', '#f2b07a'],
    [8.2, '#68a1d7', '#cde4f2'],
    [16.6, '#68a1d7', '#d6e8f0'],
    [18.1, '#5e68a6', '#f0a868'],
    [19.3, '#3d3a72', '#e07e5e'],
    [20.6, '#191d43', '#4a3d6a'],
    [22, '#090e22', '#171e3d'],
    [24, '#090e22', '#171e3d'],
  ].map(([h, a, b]) => [h, AS.hexRgb(a), AS.hexRgb(b)]);

  function skyAt(hour) {
    for (let k = 0; k < SKY.length - 1; k++) {
      const a = SKY[k], b = SKY[k + 1];
      if (hour >= a[0] && hour <= b[0]) {
        const t = (hour - a[0]) / (b[0] - a[0] || 1);
        return { top: AS.mixRgb(a[1], b[1], t), bot: AS.mixRgb(a[2], b[2], t) };
      }
    }
    return { top: SKY[0][1], bot: SKY[0][2] };
  }

  class Renderer {
    constructor(canvas) {
      this.canvas = canvas;
      this.ctx = canvas.getContext('2d', { alpha: false });
      this.lut = AS.buildColorLUT();
      this.view = document.createElement('canvas');
      this.vctx = this.view.getContext('2d');
      this.img = null; this.buf = null; this.vw = 0; this.vh = 0;
      this.cam = { x: 0, y: 0, zoom: 3 };
      this.zoomLevels = [1, 1.5, 2, 2.5, 3, 4, 5, 6, 8, 10, 12, 16];
      this.precip = [];
      this.flash = 0;
      this.show = { plan: false, moisture: false, pher: false, temp: false, roles: 'pips' };
      this.markers = [];
      this.follow = null;
      this.effects = [];
      this.frameN = 0;
      this.planTint = 0;
    }

    resize() {
      this.dpr = Math.min(window.devicePixelRatio || 1, 2);
      this.canvas.width = Math.round(window.innerWidth * this.dpr);
      this.canvas.height = Math.round(window.innerHeight * this.dpr);
      this.canvas.style.width = window.innerWidth + 'px';
      this.canvas.style.height = window.innerHeight + 'px';
      this.clampCam();
    }

    attach(sim) {
      this.sim = sim;
      const rng = new AS.RNG(sim.seed + ':render');
      this.makeClouds(rng);
      this.makeBackdropShapes(rng, sim);
      this.stars = [];
      for (let k = 0; k < 220; k++) this.stars.push([rng.next(), rng.next() * 0.75, rng.next(), rng.range(0.5, 1.6)]);
      this.backdropKey = '';
      this.precip = [];
      this.markers = [];
      this.effects = [];
      const e = sim.nest && sim.nest.entrances[0];
      // zoom so the young nest fills a good part of the screen, ground line ~30% from the top
      const zl = this.zoomLevels;
      const want = this.canvas.height / 250;
      this.cam.zoom = zl.reduce((b, z) => (Math.abs(z - want) < Math.abs(b - want) ? z : b), 3);
      const vh = this.canvas.height / this.cam.zoom;
      this.cam.x = e ? e.x : sim.world.W / 2;
      this.cam.y = sim.world.surfBase - vh * 0.3 + vh / 2;
      this.clampCam();
    }

    // ---- Camera ------------------------------------------------------
    clampCam() {
      if (!this.sim) return;
      const fit = this.fitZoom();
      if (this.cam.zoom < fit) this.cam.zoom = Math.ceil(fit * 1000) / 1000;
      const W = this.sim.world.W, H = this.sim.world.H, z = this.cam.zoom;
      const hw = this.canvas.width / z / 2, hh = this.canvas.height / z / 2;
      this.cam.x = W <= hw * 2 ? W / 2 : AS.clamp(this.cam.x, hw, W - hw);
      this.cam.y = H <= hh * 2 ? H / 2 : AS.clamp(this.cam.y, hh, H - hh);
    }
    screenToWorld(sx, sy) {
      const z = this.cam.zoom;
      return [this.cam.x + (sx * this.dpr - this.canvas.width / 2) / z, this.cam.y + (sy * this.dpr - this.canvas.height / 2) / z];
    }
    worldToScreen(wx, wy) {
      const z = this.cam.zoom;
      return [(wx - this.cam.x) * z + this.canvas.width / 2, (wy - this.cam.y) * z + this.canvas.height / 2];
    }
    // smallest zoom at which the world still covers the whole window (no sky past the edges)
    fitZoom() {
      if (!this.sim) return 1;
      return Math.max(this.canvas.width / this.sim.world.W, this.canvas.height / this.sim.world.H);
    }
    levels() {
      const fit = this.fitZoom();
      return [Math.ceil(fit * 1000) / 1000].concat(this.zoomLevels.filter((z) => z > fit + 0.05));
    }
    zoomAt(sx, sy, dir) {
      const zl = this.levels();
      let idx = zl.indexOf(this.cam.zoom);
      if (idx < 0) idx = zl.findIndex((z) => z >= this.cam.zoom);
      const n = AS.clamp(idx + dir, 0, zl.length - 1);
      if (n === idx) return;
      const [wx, wy] = this.screenToWorld(sx, sy);
      this.cam.zoom = zl[n];
      // keep the point under the cursor fixed
      const z = this.cam.zoom;
      this.cam.x = wx - (sx * this.dpr - this.canvas.width / 2) / z;
      this.cam.y = wy - (sy * this.dpr - this.canvas.height / 2) / z;
      this.clampCam();
    }

    // ---- Procedural sprites --------------------------------------------
    makeClouds(rng) {
      const tones = [
        ['#f5f7f9', '#dfe5ec', '#c9d1db'],
        ['#c3cad3', '#a9b1bc', '#949ca8'],
        ['#7f8792', '#69717c', '#575e68'],
      ];
      this.cloudSprites = tones.map(() => []);
      for (let s = 0; s < 16; s++) {
        const w = rng.irange(24, 60), h = Math.round(w * rng.range(0.3, 0.45));
        const puffs = [];
        const n = rng.irange(4, 8);
        for (let k = 0; k < n; k++) {
          const px = rng.range(0.15, 0.85) * w, r = rng.range(0.18, 0.36) * w * (1 - Math.abs(px / w - 0.5));
          puffs.push([px, h - r * rng.range(0.7, 1.1) - 2, Math.max(4, r)]);
        }
        tones.forEach((tone, ti) => {
          const c = document.createElement('canvas');
          c.width = w; c.height = h;
          const g = c.getContext('2d');
          const data = g.createImageData(w, h);
          const u = new Uint32Array(data.data.buffer);
          for (let y = 0; y < h; y++) {
            for (let x = 0; x < w; x++) {
              let inside = false, light = 0;
              for (const [px, py, r] of puffs) {
                const dx = x - px, dy = y - py;
                if (dx * dx + dy * dy <= r * r && y < h - 1) { inside = true; light = Math.max(light, -dy / r * 0.8 - dx / r * 0.2); }
              }
              if (!inside) continue;
              const k = light > 0.35 ? 0 : light > -0.2 ? 1 : 2;
              u[y * w + x] = AS.hexU32(tone[k]);
            }
          }
          g.putImageData(data, 0, 0);
          this.cloudSprites[ti].push(c);
        });
      }
    }

    makeBackdropShapes(rng, sim) {
      const W = sim.world.W, base = sim.world.surfBase;
      const style = sim.biome.backdrop.style;
      const layers = [];
      for (let L = 0; L < 2; L++) {
        const items = [];
        const hills = [];
        const amp = style === 'mesa' ? 34 : style === 'flat' ? 10 : 18;
        const off = rng.range(0, 1000);
        const n2 = new AS.Noise(rng.fork('bd' + L));
        for (let x = 0; x <= W; x += 4) {
          let h = n2.fbm1(x * 0.004 + off, 3) * amp + amp * 0.6;
          if (style === 'mesa' && L === 0) h = Math.round(h / 12) * 12 + 6;
          hills.push([x, base - 6 - Math.max(2, h) * (L === 0 ? 1.3 : 0.7)]);
        }
        const density = { round: 0.07, mixed: 0.09, mesa: 0.012, flat: 0.018, jungle: 0.11 }[style] || 0.06;
        const count = Math.round(W * density * (L === 0 ? 1.15 : 0.8));
        for (let k = 0; k < count; k++) {
          const x = rng.range(-10, W + 10);
          let kind = 'round';
          if (style === 'mixed' && rng.chance(0.45)) kind = 'pine';
          if (style === 'jungle' && rng.chance(0.25)) kind = 'palm';
          if (style === 'mesa') kind = rng.chance(0.6) ? 'shrub' : 'round';
          const s = (L === 0 ? rng.range(0.6, 1.05) : rng.range(0.8, 1.35));
          items.push({ x, kind, h: rng.range(38, 80) * s, r: rng.range(9, 17) * s, puffs: rng.irange(1, 3), off: rng.next() });
        }
        items.sort((a, b) => a.h - b.h);
        layers.push({ items, hills, p: L === 0 ? 0.35 : 0.6 });
      }
      this.bdShapes = layers;
    }

    renderBackdrop(sim, skyBot, light) {
      const W = sim.world.W, base = sim.world.surfBase;
      const bd = sim.biome.backdrop;
      const season = sim.time.season, snowy = sim.biome.climate.snow;
      const key = `${season}|${Math.round(light * 40)}|${skyBot.map((v) => v >> 3).join(',')}`;
      if (key === this.backdropKey) return;
      this.backdropKey = key;
      if (!this.bdCanvas) this.bdCanvas = [document.createElement('canvas'), document.createElement('canvas')];
      const night = [14, 18, 44];
      this.bdShapes.forEach((layer, L) => {
        const c = this.bdCanvas[L];
        // reach well below the lowest valley so the sky can never peek through under the backdrop
        let low = base; for (let x = 0; x < W; x += 4) low = Math.max(low, sim.world.surf[x]);
        c.width = W; c.height = low + 24;
        const g = c.getContext('2d');
        let col = AS.hexRgb(L === 0 ? bd.far : bd.near);
        if (season === 2) col = AS.mixRgb(col, [190, 130, 70], 0.38);
        if (season === 3 && snowy) col = AS.mixRgb(col, [150, 150, 140], 0.45);
        if (season === 0) col = AS.mixRgb(col, [140, 190, 110], 0.12);
        const haze = L === 0 ? 0.5 : 0.22;
        col = AS.mixRgb(col, skyBot, haze);
        const lit = (c3) => AS.mixRgb(AS.shadeRgb(c3, 0.35 + 0.65 * light), night, (1 - light) * 0.35);
        const dark = AS.rgbCss(lit(AS.shadeRgb(col, 0.86)));
        const mid = AS.rgbCss(lit(col));
        const hi = AS.rgbCss(lit(AS.shadeRgb(col, 1.1)));
        const trunk = AS.rgbCss(lit(AS.mixRgb(AS.hexRgb(bd.trunk), skyBot, haze)));
        g.clearRect(0, 0, c.width, c.height);
        for (const it of layer.items) {
          const top = base - it.h;
          if (it.kind === 'pine') {
            g.fillStyle = trunk; g.fillRect(it.x - 1, top + it.h * 0.6, 2, it.h * 0.4);
            g.fillStyle = dark;
            g.beginPath(); g.moveTo(it.x, top); g.lineTo(it.x - it.r * 0.8, base - it.h * 0.15); g.lineTo(it.x + it.r * 0.8, base - it.h * 0.15); g.fill();
            g.fillStyle = mid;
            g.beginPath(); g.moveTo(it.x, top); g.lineTo(it.x - it.r * 0.5, base - it.h * 0.35); g.lineTo(it.x, base - it.h * 0.35); g.fill();
            continue;
          }
          if (it.kind === 'palm') {
            g.strokeStyle = trunk; g.lineWidth = 2; g.beginPath(); g.moveTo(it.x, base); g.quadraticCurveTo(it.x + 6, top + it.h * 0.5, it.x + 3, top); g.stroke();
            g.fillStyle = mid;
            for (let f = 0; f < 6; f++) { g.beginPath(); g.ellipse(it.x + 3 + Math.cos(f) * it.r * 0.6, top + Math.sin(f * 2) * 2, it.r * 0.7, 2.5, f * 0.5, 0, Math.PI * 2); g.fill(); }
            continue;
          }
          if (it.kind === 'shrub') {
            g.fillStyle = dark; g.beginPath(); g.ellipse(it.x, base - 2, it.r * 0.9, it.r * 0.5, 0, 0, Math.PI * 2); g.fill();
            continue;
          }
          if (!(season === 3 && snowy)) {
            g.fillStyle = trunk; g.fillRect(it.x - 1.5, top + it.r, 3, it.h - it.r);
            for (let p = 0; p < it.puffs; p++) {
              const ox = (p - (it.puffs - 1) / 2) * it.r * 0.9, oy = (p % 2) * it.r * 0.35;
              g.fillStyle = dark; g.beginPath(); g.arc(it.x + ox, top + it.r + oy, it.r, 0, Math.PI * 2); g.fill();
              g.fillStyle = mid; g.beginPath(); g.arc(it.x + ox - it.r * 0.15, top + it.r + oy - it.r * 0.15, it.r * 0.82, 0, Math.PI * 2); g.fill();
              g.fillStyle = hi; g.beginPath(); g.arc(it.x + ox - it.r * 0.4, top + it.r + oy - it.r * 0.4, it.r * 0.35, 0, Math.PI * 2); g.fill();
            }
          } else {
            // bare winter trees
            g.strokeStyle = trunk; g.lineWidth = 1.5;
            g.beginPath(); g.moveTo(it.x, base); g.lineTo(it.x, top + it.r * 0.5); g.stroke();
            g.lineWidth = 1;
            for (let b = 0; b < 4; b++) {
              const by = top + it.r * (0.6 + b * 0.35), dx = (b % 2 ? 1 : -1) * it.r * 0.8;
              g.beginPath(); g.moveTo(it.x, by + it.r * 0.4); g.lineTo(it.x + dx, by - it.r * 0.2); g.stroke();
            }
          }
        }
        // ground hills in front
        g.fillStyle = L === 0 ? dark : mid;
        g.beginPath(); g.moveTo(0, c.height);
        for (const [x, y] of layer.hills) g.lineTo(x, y + (L === 0 ? 6 : 10));
        g.lineTo(W, c.height); g.closePath(); g.fill();
      });
    }

    // ---- Frame ------------------------------------------------------------
    frame(sim, realDt, speed) {
      this.frameN++;
      const ctx = this.ctx, cw = this.canvas.width, ch = this.canvas.height;
      const world = sim.world, time = sim.time, weather = sim.weather;
      if (this.follow) {
        const f = this.follow;
        if (f.alive === false) this.follow = null;
        else { this.cam.x += (f.x - this.cam.x) * 0.15; this.cam.y += (f.y - this.cam.y) * 0.15; }
      }
      this.clampCam();
      const z = this.cam.zoom;
      const hour = time.hour;
      const daylight = time.daylight;
      const sky = skyAt(hour);
      const cloud = weather.cloud;
      const grey = AS.shadeRgb([128, 138, 150], 0.25 + 0.75 * daylight);
      const greyB = AS.shadeRgb([166, 174, 184], 0.25 + 0.75 * daylight);
      const skyTop = AS.mixRgb(sky.top, grey, cloud * 0.75);
      const skyBot = AS.mixRgb(sky.bot, greyB, cloud * 0.75);
      const light = AS.clamp(0.28 + 0.72 * daylight * (1 - cloud * 0.35), 0, 1);

      // world -> screen helpers
      const left = this.cam.x - cw / z / 2, top = this.cam.y - ch / z / 2;
      const sy = (wy) => (wy - top) * z;
      const sx = (wx) => (wx - left) * z;
      const horizon = sy(world.surfBase);

      // sky gradient
      const grd = ctx.createLinearGradient(0, sy(0), 0, Math.max(sy(0) + 1, horizon));
      grd.addColorStop(0, AS.rgbCss(skyTop));
      grd.addColorStop(1, AS.rgbCss(skyBot));
      ctx.fillStyle = grd;
      ctx.fillRect(0, 0, cw, ch);

      if (horizon > 0) {
        // stars
        const nightA = (1 - daylight) * (1 - cloud * 0.9);
        if (nightA > 0.02) {
          const t = performance.now() / 1000;
          for (const [px, py, ph, s] of this.stars) {
            const yy = sy(py * world.surfBase);
            if (yy > horizon - 20) continue;
            const a = nightA * (0.55 + 0.45 * Math.sin(t * 1.3 + ph * 20));
            ctx.fillStyle = `rgba(255,250,235,${a.toFixed(3)})`;
            const ss = Math.max(1, Math.round(s * z / 3));
            ctx.fillRect(Math.round(px * cw), Math.round(yy), ss, ss);
          }
        }
        this.drawSunMoon(ctx, hour, cw, horizon, z, cloud);
        // clouds (high, slow parallax)
        const tone = cloud > 0.85 ? 2 : cloud > 0.55 ? 1 : 0;
        ctx.imageSmoothingEnabled = false;
        ctx.globalAlpha = 0.25 + 0.75 * (0.35 + 0.65 * daylight);
        for (const c of weather.clouds) {
          const spr = this.cloudSprites[tone][c.sprite];
          const wx = c.x + (this.cam.x - c.x) * 0.15;
          const w = spr.width * c.scale * z, h = spr.height * c.scale * z;
          const x = sx(wx) - w / 2, y = sy(c.y);
          if (x > cw || x + w < 0 || y > horizon) continue;
          ctx.drawImage(spr, Math.round(x), Math.round(y), Math.round(w), Math.round(h));
        }
        ctx.globalAlpha = 1;
        // parallax backdrop
        this.renderBackdrop(sim, skyBot.map((v) => v | 0), light);
        for (let L = 0; L < 2; L++) {
          const c = this.bdCanvas[L], p = this.bdShapes[L].p;
          const lx0 = left * p + (world.W / 2) * (1 - p);
          ctx.imageSmoothingEnabled = true;
          ctx.drawImage(c, (0 - lx0) * z, sy(0), c.width * z, c.height * z);
        }
      }

      // the pixel world
      this.buildView(sim);
      ctx.imageSmoothingEnabled = false;
      const ox = (this.x0 - left) * z, oy = (this.y0 - top) * z;
      ctx.drawImage(this.view, 0, 0, this.vw, this.vh, Math.round(ox), Math.round(oy), Math.round(this.vw * z), Math.round(this.vh * z));

      this.drawWeatherFx(ctx, sim, sx, sy, z, realDt, speed, light);
      this.drawEffects(ctx, sx, sy, z);
      this.drawOverlays(ctx, sim, sx, sy, z);
      this.drawMarkers(ctx, sx, sy, z);
      if (this.overlayHook) this.overlayHook(ctx, sx, sy, z);
    }

    drawSunMoon(ctx, hour, cw, horizon, z, cloud) {
      const draw = (t, r, col, glow) => {
        if (t < 0 || t > 1) return;
        const x = cw * (0.1 + 0.8 * t);
        const y = horizon - Math.sin(Math.PI * t) * Math.max(120, horizon * 0.82) + 20;
        const rr = r * Math.max(2, z) / 3 * 3;
        if (glow) {
          const g = ctx.createRadialGradient(x, y, rr * 0.5, x, y, rr * 3.2);
          g.addColorStop(0, glow); g.addColorStop(1, 'rgba(255,240,200,0)');
          ctx.fillStyle = g; ctx.fillRect(x - rr * 3.2, y - rr * 3.2, rr * 6.4, rr * 6.4);
        }
        ctx.globalAlpha = 1 - cloud * 0.75;
        ctx.fillStyle = col;
        // chunky pixel disc
        const px = Math.max(2, Math.round(z));
        const R = Math.round(rr / px);
        for (let j = -R; j <= R; j++) {
          const span = Math.floor(Math.sqrt(R * R - j * j));
          ctx.fillRect(Math.round(x - span * px), Math.round(y + j * px), (span * 2 + 1) * px, px);
        }
        ctx.globalAlpha = 1;
      };
      draw((hour - 5.8) / 14.4, 6, '#fff3c4', 'rgba(255,236,170,0.55)');
      let mt = (hour - 19) / 11;
      if (hour < 7) mt = (hour + 5) / 11;
      draw(mt, 5, '#e9eef7', 'rgba(200,215,255,0.18)');
    }

    buildView(sim) {
      const world = sim.world, W = world.W, H = world.H;
      const z = this.cam.zoom, cw = this.canvas.width, ch = this.canvas.height;
      const x0 = Math.floor(this.cam.x - cw / z / 2), y0 = Math.floor(this.cam.y - ch / z / 2);
      const vw = Math.ceil(cw / z) + 2, vh = Math.ceil(ch / z) + 2;
      if (vw !== this.vw || vh !== this.vh || !this.img) {
        this.vw = vw; this.vh = vh;
        this.view.width = vw; this.view.height = vh;
        this.img = this.vctx.createImageData(vw, vh);
        this.buf = new Uint32Array(this.img.data.buffer);
      }
      this.x0 = x0; this.y0 = y0;
      const buf = this.buf, lut = this.lut;
      const { mat, sub, moist, shade, bg, flags } = world;
      const flora = sim.plants.flora;
      const base = world.surfBase;
      const tickShift = (sim.time.tick >> 4);
      const showPlan = this.show.plan, showMoist = this.show.moisture, showPher = this.show.pher;
      const pher = world.pher;
      const soil = P.soil, moistHold = P.moistHold;
      const ROOT = M.ROOT, WATER = M.WATER, AIR = M.AIR, LOOSE = M.LOOSE, FOOD = M.FOOD;
      let o = 0;
      for (let yy = 0; yy < vh; yy++) {
        const y = y0 + yy;
        if (y < 0 || y >= H) { buf.fill(0, o, o + vw); o += vw; continue; }
        const dl = y <= base ? 0 : Math.min(7, ((y - base) * 9 / (H - base)) | 0);
        const row = y * W;
        for (let xx = 0; xx < vw; xx++, o++) {
          const x = x0 + xx;
          if (x < 0 || x >= W) { buf[o] = 0; continue; }
          const i = row + x;
          const m = mat[i];
          let c;
          if (m === AIR) {
            if (bg[i]) c = lut[((((V.TUNNEL * 4 + (shade[i] >> 6)) * 8) * 2) * 8) + dl];
            else c = flora[i];
          } else {
            const vis = (m === LOOSE || m === FOOD) ? AS.visualId(m, sub[i]) : m;
            let sh = shade[i] >> 6;
            const mo = moistHold[m] ? moist[i] >> 5 : 0;
            let rim = 0;
            if (soil[m] || m === ROOT) {
              if ((mat[i - 1] === AIR && bg[i - 1]) || (mat[i + 1] === AIR && bg[i + 1]) ||
                (mat[i - W] === AIR && bg[i - W]) || (mat[i + W] === AIR && bg[i + W])) rim = 1;
            } else if (m === WATER) {
              sh = ((shade[i] >> 6) + (((x >> 2) + tickShift + (y >> 1)) >> 3)) & 3;
              if (y > 0 && mat[i - W] === AIR) sh = 3;
            }
            c = lut[((((vis * 4 + sh) * 8 + mo) * 2 + rim) * 8) + dl];
            if (showPlan && (flags[i] & 1) && ((x + y) & 1)) c = blend(c, 0xffffffff, 0.45);
            if (showMoist && moistHold[m]) c = blend(c, 0xffd06020, moist[i] / 255 * 0.85);
          }
          if (showPlan && m === AIR && (flags[i] & 1) && bg[i] && ((x + y) & 3) === 0) c = blend(c, 0xffffffff, 0.12);
          if (showPher && pher[i] > 0.02) c = blend(c || 0xff000000, 0xff40e060, Math.min(0.8, pher[i]));
          buf[o] = c;
        }
      }
      // entities
      if (AS.drawWorldEntities) AS.drawWorldEntities(this, sim);
      this.vctx.putImageData(this.img, 0, 0);
      // daylight tint for everything above the ground line
      const daylight = sim.time.daylight, cloud = sim.weather.cloud;
      const dark = (1 - daylight) * 0.62 + cloud * 0.12;
      if (dark > 0.02) {
        const g = this.vctx;
        g.globalCompositeOperation = 'source-atop';
        g.fillStyle = `rgba(14,20,52,${dark.toFixed(3)})`;
        g.beginPath();
        g.moveTo(0, 0); g.lineTo(vw, 0);
        for (let xx = vw; xx >= 0; xx--) {
          const x = AS.clamp(x0 + xx, 0, W - 1);
          g.lineTo(xx, world.surf[x] - y0 + 2);
        }
        g.closePath(); g.fill();
        // soft fade a few cells into the ground
        g.fillStyle = `rgba(14,20,52,${(dark * 0.35).toFixed(3)})`;
        g.beginPath();
        for (let xx = 0; xx <= vw; xx++) { const x = AS.clamp(x0 + xx, 0, W - 1); g.lineTo(xx, world.surf[x] - y0 + 2); }
        for (let xx = vw; xx >= 0; xx--) { const x = AS.clamp(x0 + xx, 0, W - 1); g.lineTo(xx, world.surf[x] - y0 + 7); }
        g.closePath(); g.fill();
        g.globalCompositeOperation = 'source-over';
      }
    }

    plot(x, y, c) {
      x = (x | 0) - this.x0; y = (y | 0) - this.y0;
      if (x >= 0 && y >= 0 && x < this.vw && y < this.vh) this.buf[y * this.vw + x] = c;
    }
    inView(x, y, pad = 4) {
      return x >= this.x0 - pad && y >= this.y0 - pad && x < this.x0 + this.vw + pad && y < this.y0 + this.vh + pad;
    }

    drawWeatherFx(ctx, sim, sx, sy, z, dt, speed, light) {
      const w = sim.weather, world = sim.world;
      const rate = w.rain;
      const snow = w.precipSnow;
      const fdt = Math.min(dt, 0.05) * 60;
      const vspd = snow ? 0.35 : 3.2;
      if (rate > 0.02) {
        const want = rate * (this.vw / 100) * (snow ? 9 : 14) * fdt;
        let n = Math.floor(want + Math.random());
        while (n-- > 0) {
          this.precip.push({ x: this.x0 + Math.random() * this.vw, y: this.y0 - 6 + Math.random() * 4, s: Math.random() });
        }
      }
      const wind = w.wind * w.windDir * (snow ? 0.6 : 1.1);
      ctx.lineWidth = Math.max(1, z * 0.35);
      ctx.strokeStyle = snow ? 'rgba(250,252,255,0.9)' : `rgba(190,205,225,${(0.35 + light * 0.25).toFixed(2)})`;
      ctx.fillStyle = 'rgba(250,252,255,0.9)';
      ctx.beginPath();
      const keep = [];
      for (const p of this.precip) {
        p.y += vspd * (0.7 + p.s * 0.6) * fdt;
        p.x += (wind + (snow ? Math.sin(p.y * 0.2 + p.s * 9) * 0.3 : 0)) * fdt;
        const ix = p.x | 0, iy = p.y | 0;
        if (iy >= 0 && ix >= 0 && ix < world.W && iy < world.H && world.mat[iy * world.W + ix] !== M.AIR) {
          if (!snow && Math.random() < 0.3) this.effects.push({ k: 'splash', x: p.x, y: p.y - 1, t: 6 });
          continue;
        }
        if (iy >= world.H || p.y > this.y0 + this.vh + 4) continue;
        keep.push(p);
        if (snow) ctx.rect(sx(p.x), sy(p.y), Math.max(1, z * 0.6), Math.max(1, z * 0.6));
        else { ctx.moveTo(sx(p.x), sy(p.y)); ctx.lineTo(sx(p.x - wind * 1.5), sy(p.y - 4)); }
      }
      if (snow) ctx.fill(); else ctx.stroke();
      this.precip = keep.length > 6000 ? keep.slice(-6000) : keep;

      // lightning
      if (w.lightning) {
        const L = w.lightning;
        if (L.t > 12) this.flash = 1;
        ctx.strokeStyle = 'rgba(255,255,230,0.95)';
        ctx.lineWidth = Math.max(2, z * 0.8);
        ctx.shadowColor = 'rgba(200,210,255,0.9)'; ctx.shadowBlur = 18;
        ctx.beginPath();
        L.path.forEach(([x, y], k) => (k ? ctx.lineTo(sx(x), sy(y)) : ctx.moveTo(sx(x), sy(y))));
        ctx.stroke();
        ctx.shadowBlur = 0;
      }
      if (this.flash > 0.01) {
        ctx.fillStyle = `rgba(235,240,255,${(this.flash * 0.55).toFixed(3)})`;
        ctx.fillRect(0, 0, this.canvas.width, this.canvas.height);
        this.flash *= Math.pow(0.82, fdt);
      }
      // fog
      if (w.fog > 0.03) {
        const hy = sy(world.surfBase);
        const g = ctx.createLinearGradient(0, hy - 120 * z / 3, 0, hy + 20 * z / 3);
        g.addColorStop(0, 'rgba(225,230,235,0)');
        g.addColorStop(0.6, `rgba(225,230,235,${(w.fog * 0.55).toFixed(3)})`);
        g.addColorStop(1, `rgba(225,230,235,${(w.fog * 0.25).toFixed(3)})`);
        ctx.fillStyle = g;
        ctx.fillRect(0, hy - 120 * z / 3, this.canvas.width, 140 * z / 3);
      }
    }

    drawEffects(ctx, sx, sy, z) {
      const keep = [];
      for (const e of this.effects) {
        e.t -= 1;
        if (e.t <= 0) continue;
        keep.push(e);
        if (e.k === 'splash') {
          ctx.fillStyle = 'rgba(200,220,240,0.6)';
          const r = (6 - e.t) * 0.4;
          ctx.fillRect(sx(e.x - r), sy(e.y), Math.max(1, z * 0.5), Math.max(1, z * 0.5));
          ctx.fillRect(sx(e.x + r), sy(e.y), Math.max(1, z * 0.5), Math.max(1, z * 0.5));
        } else if (e.k === 'ring') {
          ctx.strokeStyle = e.c || 'rgba(255,220,120,0.8)';
          ctx.lineWidth = 2;
          ctx.beginPath(); ctx.arc(sx(e.x), sy(e.y), (e.r0 || 4) * z * (1 + (e.T - e.t) / e.T), 0, Math.PI * 2); ctx.stroke();
        } else if (e.k === 'text') {
          ctx.font = `${Math.round(10 * this.dpr)}px Georgia, serif`;
          ctx.fillStyle = e.c || '#fff';
          ctx.fillText(e.s, sx(e.x), sy(e.y) - (e.T - e.t) * 0.5);
        } else if (e.k === 'soul') {
          // a little pale wisp rising from where an ant died
          const p = 1 - e.t / e.T, s = Math.max(2, z * 0.5);
          ctx.fillStyle = `rgba(245,240,230,${(0.75 * (1 - p)).toFixed(3)})`;
          const x = sx(e.x + 0.5) + Math.sin(p * 9) * s, y = sy(e.y) - p * 10 * s;
          ctx.fillRect(x - s / 2, y - s * 1.5, s, s * 3);
          ctx.fillRect(x - s * 1.5, y - s / 2, s * 3, s);
        }
      }
      this.effects = keep.length > 400 ? keep.slice(-400) : keep;
    }

    // Floating, fading event markers anchored to world positions (from the story chronicle)
    drawMarkers(ctx, sx, sy, z) {
      if (!this.markers.length) return;
      const keep = [];
      const fs = Math.round(13 * this.dpr);
      ctx.textBaseline = 'middle';
      const placed = [];   // pill rects already drawn this frame, so neighbours stack instead of overlapping
      for (const m of this.markers) {
        m.t -= 1;
        if (m.t <= 0) continue;
        keep.push(m);
        const age = 1 - m.t / m.T;
        const a = age < 0.08 ? age / 0.08 : m.t < m.T * 0.3 ? m.t / (m.T * 0.3) : 1;
        const x = sx(m.x + 0.5), y0 = sy(m.y);
        if (x < -100 || x > this.canvas.width + 100 || y0 < -100 || y0 > this.canvas.height + 100) continue;
        let y = y0 - 26 * this.dpr - Math.min(1, age * 4) * 8 * this.dpr;
        ctx.font = `${fs}px "Segoe UI Emoji", "Segoe UI", sans-serif`;
        const label = m.label || '';
        const tw = ctx.measureText(m.icon).width + (label ? ctx.measureText(' ' + label).width : 0);
        const pw = tw + 14 * this.dpr, ph = 20 * this.dpr;
        for (let guard = 0; guard < 8; guard++) {
          const hit = placed.find((p) => Math.abs(p.x - x) < (p.w + pw) / 2 + 2 && Math.abs(p.y - y) < ph + 2);
          if (!hit) break;
          y = hit.y - ph - 3 * this.dpr;
        }
        placed.push({ x, y, w: pw });
        ctx.globalAlpha = a;
        // pin
        ctx.strokeStyle = 'rgba(255,245,220,0.7)';
        ctx.lineWidth = Math.max(1, this.dpr);
        ctx.beginPath(); ctx.moveTo(x, y + 10 * this.dpr); ctx.lineTo(x, y0 - 3); ctx.stroke();
        ctx.fillStyle = m.kind === 'bad' ? '#e0705f' : m.kind === 'good' ? '#8fcf6e' : '#e9dcc0';
        ctx.beginPath(); ctx.arc(x, y0 - 2, 2.5 * this.dpr, 0, Math.PI * 2); ctx.fill();
        // pill with icon + label
        ctx.fillStyle = m.kind === 'bad' ? 'rgba(90,30,24,0.85)' : m.kind === 'good' ? 'rgba(28,70,40,0.85)' : 'rgba(22,19,15,0.8)';
        roundRect(ctx, x - pw / 2, y - ph / 2, pw, ph, 9 * this.dpr);
        ctx.fill();
        ctx.fillStyle = '#f6efe2';
        ctx.fillText(m.icon + (label ? ' ' + label : ''), x - tw / 2, y + 1);
      }
      ctx.globalAlpha = 1;
      ctx.textBaseline = 'alphabetic';
      this.markers = keep.length > 60 ? keep.slice(-60) : keep;
    }

    // Queen's crown, creature name tags & health bars, highlight rings
    drawOverlays(ctx, sim, sx, sy, z) {
      const dpr = this.dpr, now = performance.now() / 1000;
      const q = sim.colony && sim.colony.queen;
      if (q && q.alive && this.inView(q.x, q.y, 20)) {
        const x = sx(q.x + 0.5), y = sy(q.y + 0.5);
        // soft royal glow
        const gr = Math.max(26 * dpr, z * 7) * (1 + Math.sin(now * 2) * 0.08);
        const g = ctx.createRadialGradient(x, y, 0, x, y, gr);
        g.addColorStop(0, 'rgba(255,214,110,0.32)'); g.addColorStop(1, 'rgba(255,214,110,0)');
        ctx.fillStyle = g; ctx.fillRect(x - gr, y - gr, gr * 2, gr * 2);
        // pixel crown, bobbing above her
        const p = Math.max(2 * dpr, Math.round(z * 0.55));
        const cy = y - Math.max(16 * dpr, z * 5) + Math.sin(now * 3) * p * 0.6;
        const crown = ['#..#..#', '##.#.##', '#######', '#r#b#r#', '#######'];
        const cx0 = x - 3.5 * p;
        for (let r = 0; r < crown.length; r++) for (let c = 0; c < 7; c++) {
          const ch = crown[r][c];
          if (ch === '.') continue;
          ctx.fillStyle = ch === 'r' ? '#d6403a' : ch === 'b' ? '#4f8fe0' : (r === 0 || c === 0 ? '#ffe28a' : r === 4 ? '#b8860f' : '#f2c23c');
          ctx.fillRect(Math.round(cx0 + c * p), Math.round(cy + r * p), p, p);
        }
      }
      // creature tags
      if (sim.creatures) {
        ctx.font = `${Math.round(11 * dpr)}px Georgia, serif`;
        ctx.textAlign = 'center';
        for (const c of sim.creatures.list) {
          if (!c.alive || c.type === 'bird' || !this.inView(c.x, c.y, 10)) continue;
          const hurt = c.hp < c.maxHp - 0.01;
          if (c.type === 'raider' && !hurt) continue;
          const x = sx(c.x + 0.5), y = sy(c.y) - Math.max(14 * dpr, z * (c.type === 'mole' ? 7 : 5));
          if (c.type !== 'raider') {
            ctx.fillStyle = 'rgba(0,0,0,0.55)'; ctx.fillText(AS.CREATURES[c.type].name, x + 1, y - 5 * dpr + 1);
            ctx.fillStyle = c.threat ? '#ffd2c8' : '#f3ead8'; ctx.fillText(AS.CREATURES[c.type].name, x, y - 5 * dpr);
          }
          if (hurt || c.threat) {
            const bw = (c.type === 'raider' ? 14 : 34) * dpr, bh = 4 * dpr, f = Math.max(0, c.hp / c.maxHp);
            ctx.fillStyle = 'rgba(0,0,0,0.6)'; ctx.fillRect(x - bw / 2 - 1, y - 1, bw + 2, bh + 2);
            ctx.fillStyle = f > 0.5 ? '#7fcf5e' : f > 0.25 ? '#e8b84a' : '#e05a4a';
            ctx.fillRect(x - bw / 2, y, bw * f, bh);
          }
        }
        ctx.textAlign = 'start';
      }
    }
  }

  function roundRect(ctx, x, y, w, h, r) {
    ctx.beginPath();
    ctx.moveTo(x + r, y); ctx.arcTo(x + w, y, x + w, y + h, r); ctx.arcTo(x + w, y + h, x, y + h, r);
    ctx.arcTo(x, y + h, x, y, r); ctx.arcTo(x, y, x + w, y, r); ctx.closePath();
  }

  function blend(c, d, t) {
    const ia = 1 - t;
    const r = (c & 255) * ia + (d & 255) * t;
    const g = ((c >>> 8) & 255) * ia + ((d >>> 8) & 255) * t;
    const b = ((c >>> 16) & 255) * ia + ((d >>> 16) & 255) * t;
    return ((255 << 24) | ((b & 255) << 16) | ((g & 255) << 8) | (r & 255)) >>> 0;
  }
  AS.blendU32 = blend;
  AS.Renderer = Renderer;
})(window.AS);
