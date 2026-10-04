'use strict';
// Core: namespace, constants, RNG, noise, colour helpers.
window.AS = window.AS || {};
(function (AS) {
  AS.VERSION = '0.1.0';

  // ---- Time scale -------------------------------------------------------
  AS.TPS = 60;                    // simulation ticks per real second at 1x
  AS.DAY_TICKS = 60 * 150;        // one in-game day = 2.5 real minutes at 1x
  AS.HOUR_TICKS = AS.DAY_TICKS / 24;
  AS.SEASON_DAYS = 10;
  AS.YEAR_DAYS = AS.SEASON_DAYS * 4;
  AS.SEASONS = ['Spring', 'Summer', 'Autumn', 'Winter'];

  // ---- Small math helpers ----------------------------------------------
  AS.clamp = (v, a, b) => (v < a ? a : v > b ? b : v);
  AS.lerp = (a, b, t) => a + (b - a) * t;
  AS.smooth = (t) => t * t * (3 - 2 * t);

  // ---- RNG (sfc32 seeded by a cyrb128 string hash) -----------------------
  function cyrb128(str) {
    let h1 = 1779033703, h2 = 3144134277, h3 = 1013904242, h4 = 2773480762;
    for (let i = 0, k; i < str.length; i++) {
      k = str.charCodeAt(i);
      h1 = h2 ^ Math.imul(h1 ^ k, 597399067);
      h2 = h3 ^ Math.imul(h2 ^ k, 2869860233);
      h3 = h4 ^ Math.imul(h3 ^ k, 951274213);
      h4 = h1 ^ Math.imul(h4 ^ k, 2716044179);
    }
    h1 = Math.imul(h3 ^ (h1 >>> 18), 597399067);
    h2 = Math.imul(h4 ^ (h2 >>> 22), 2869860233);
    h3 = Math.imul(h1 ^ (h3 >>> 17), 951274213);
    h4 = Math.imul(h2 ^ (h4 >>> 19), 2716044179);
    h1 ^= h2 ^ h3 ^ h4; h2 ^= h1; h3 ^= h1; h4 ^= h1;
    return [h1 >>> 0, h2 >>> 0, h3 >>> 0, h4 >>> 0];
  }

  class RNG {
    constructor(seed) {
      const s = typeof seed === 'string' ? cyrb128(seed) : seed.slice();
      this.a = s[0] | 0; this.b = s[1] | 0; this.c = s[2] | 0; this.d = s[3] | 0;
      for (let i = 0; i < 15; i++) this.u32();
    }
    u32() {
      let a = this.a, b = this.b, c = this.c, d = this.d;
      const t = (((a + b) | 0) + d) | 0;
      d = (d + 1) | 0;
      a = b ^ (b >>> 9);
      b = (c + (c << 3)) | 0;
      c = (c << 21) | (c >>> 11);
      c = (c + t) | 0;
      this.a = a; this.b = b; this.c = c; this.d = d;
      return t >>> 0;
    }
    next() { return this.u32() / 4294967296; }
    int(n) { return Math.floor(this.next() * n); }
    range(a, b) { return a + (b - a) * this.next(); }
    irange(a, b) { return a + Math.floor((b - a + 1) * this.next()); }
    chance(p) { return this.next() < p; }
    pick(arr) { return arr[Math.floor(this.next() * arr.length)]; }
    sign() { return this.next() < 0.5 ? -1 : 1; }
    gauss() {
      let u = 0, v = 0;
      while (u === 0) u = this.next();
      while (v === 0) v = this.next();
      return Math.sqrt(-2 * Math.log(u)) * Math.cos(2 * Math.PI * v);
    }
    // Weighted pick from {key: weight} object.
    weighted(obj) {
      let total = 0;
      for (const k in obj) total += obj[k];
      let r = this.next() * total;
      for (const k in obj) { r -= obj[k]; if (r <= 0) return k; }
      return Object.keys(obj)[0];
    }
    // Exponential with given mean.
    exp(mean) { return -Math.log(1 - this.next()) * mean; }
    fork(label) { return new RNG(String(this.u32()) + ':' + label); }
    getState() { return [this.a, this.b, this.c, this.d]; }
    setState(s) { this.a = s[0] | 0; this.b = s[1] | 0; this.c = s[2] | 0; this.d = s[3] | 0; }
  }
  AS.RNG = RNG;

  // Truly random seed from the OS crypto source.
  AS.randomSeed = function () {
    const a = new Uint32Array(2);
    crypto.getRandomValues(a);
    const chars = 'ABCDEFGHJKLMNPQRSTUVWXYZ23456789';
    let s = '';
    let n = a[0], m = a[1];
    for (let i = 0; i < 5; i++) { s += chars[n % chars.length]; n = Math.floor(n / chars.length); }
    s += '-';
    for (let i = 0; i < 5; i++) { s += chars[m % chars.length]; m = Math.floor(m / chars.length); }
    return s;
  };
  AS.cryptoState = function () {
    const a = new Uint32Array(4);
    crypto.getRandomValues(a);
    return [a[0], a[1], a[2], a[3]];
  };

  // Integer hash for per-cell texture variation.
  AS.hash2 = function (x, y, s) {
    let h = (Math.imul(x, 374761393) + Math.imul(y, 668265263) + Math.imul(s, 2246822519)) | 0;
    h = Math.imul(h ^ (h >>> 13), 1274126177);
    h ^= h >>> 16;
    return h >>> 0;
  };

  // ---- Perlin noise ------------------------------------------------------
  class Noise {
    constructor(rng) {
      const p = new Uint8Array(256);
      for (let i = 0; i < 256; i++) p[i] = i;
      for (let i = 255; i > 0; i--) {
        const j = rng.int(i + 1);
        const t = p[i]; p[i] = p[j]; p[j] = t;
      }
      this.perm = new Uint8Array(512);
      for (let i = 0; i < 512; i++) this.perm[i] = p[i & 255];
    }
    static fade(t) { return t * t * t * (t * (t * 6 - 15) + 10); }
    static grad(h, x, y) {
      switch (h & 7) {
        case 0: return x + y; case 1: return -x + y; case 2: return x - y; case 3: return -x - y;
        case 4: return x; case 5: return -x; case 6: return y; default: return -y;
      }
    }
    n2(x, y) {
      const X = Math.floor(x) & 255, Y = Math.floor(y) & 255;
      x -= Math.floor(x); y -= Math.floor(y);
      const u = Noise.fade(x), v = Noise.fade(y);
      const p = this.perm;
      const a = p[X] + Y, b = p[X + 1] + Y;
      const g = Noise.grad;
      return AS.lerp(
        AS.lerp(g(p[a], x, y), g(p[b], x - 1, y), u),
        AS.lerp(g(p[a + 1], x, y - 1), g(p[b + 1], x - 1, y - 1), u),
        v
      ) * 0.7071;
    }
    fbm2(x, y, oct = 4, lac = 2, gain = 0.5) {
      let sum = 0, amp = 1, norm = 0;
      for (let i = 0; i < oct; i++) {
        sum += this.n2(x, y) * amp;
        norm += amp; amp *= gain; x *= lac; y *= lac;
      }
      return sum / norm;
    }
    fbm1(x, oct = 4, off = 0) { return this.fbm2(x, 0.37 + off, oct); }
  }
  AS.Noise = Noise;

  // ---- Colour helpers (ImageData uses little-endian ABGR uint32) --------
  AS.rgb = (r, g, b, a = 255) =>
    (((a & 255) << 24) | ((b & 255) << 16) | ((g & 255) << 8) | (r & 255)) >>> 0;
  AS.hexRgb = (h) => [parseInt(h.slice(1, 3), 16), parseInt(h.slice(3, 5), 16), parseInt(h.slice(5, 7), 16)];
  AS.hexU32 = (h, a = 255) => { const c = AS.hexRgb(h); return AS.rgb(c[0], c[1], c[2], a); };
  AS.mixRgb = (a, b, t) => [a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t];
  AS.rgbCss = (c, a = 1) => `rgba(${c[0] | 0},${c[1] | 0},${c[2] | 0},${a})`;
  AS.shadeRgb = (c, f) => [AS.clamp(c[0] * f, 0, 255), AS.clamp(c[1] * f, 0, 255), AS.clamp(c[2] * f, 0, 255)];
  AS.u32Rgb = (u) => [u & 255, (u >>> 8) & 255, (u >>> 16) & 255];

  // Tiny event bus used for notifications / UI.
  AS.bus = {
    handlers: {},
    on(evt, fn) { (this.handlers[evt] = this.handlers[evt] || []).push(fn); },
    emit(evt, data) { const hs = this.handlers[evt]; if (hs) for (const h of hs) h(data); },
  };
})(window.AS);
