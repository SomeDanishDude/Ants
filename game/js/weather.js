'use strict';
// Time of day, seasons, temperature and a random (but climate-driven) weather machine.
(function (AS) {
  const M = AS.M;

  class Time {
    constructor(tick = 0) { this.tick = tick; }
    get day() { return Math.floor(this.tick / AS.DAY_TICKS); }
    get dayFloat() { return this.tick / AS.DAY_TICKS; }
    get hour() { return (this.tick % AS.DAY_TICKS) / AS.HOUR_TICKS; }
    get season() { return Math.floor(this.day / AS.SEASON_DAYS) % 4; }
    get dayOfSeason() { return this.day % AS.SEASON_DAYS; }
    get year() { return Math.floor(this.day / AS.YEAR_DAYS); }
    // 0 = night, 1 = full daylight
    get daylight() {
      const h = this.hour;
      if (h < 5 || h > 20.5) return 0;
      if (h < 7.5) return AS.smooth((h - 5) / 2.5);
      if (h > 18) return AS.smooth((20.5 - h) / 2.5);
      return 1;
    }
    clock() {
      const h = this.hour;
      const hh = Math.floor(h), mm = Math.floor((h - hh) * 60);
      return String(hh).padStart(2, '0') + ':' + String(mm - (mm % 10)).padStart(2, '0');
    }
  }
  AS.Time = Time;

  const WS = AS.WEATHER_STATES = {
    clear: { cloud: 0.06, rain: 0, wind: 0.15, temp: 1.5, mean: 0.9, label: 'Clear' },
    partly: { cloud: 0.35, rain: 0, wind: 0.25, temp: 0, mean: 0.6, label: 'Partly cloudy' },
    overcast: { cloud: 0.8, rain: 0, wind: 0.3, temp: -1, mean: 0.45, label: 'Overcast' },
    drizzle: { cloud: 0.85, rain: 0.12, wind: 0.25, temp: -2, mean: 0.35, label: 'Drizzle' },
    rain: { cloud: 0.93, rain: 0.4, wind: 0.4, temp: -3, mean: 0.32, label: 'Rain' },
    storm: { cloud: 1, rain: 0.72, wind: 0.85, temp: -4, mean: 0.17, label: 'Thunderstorm', lightning: 1 },
    deluge: { cloud: 1, rain: 1.0, wind: 0.6, temp: -4, mean: 0.13, label: 'Deluge', lightning: 0.6 },
    fog: { cloud: 0.5, rain: 0, wind: 0.04, temp: -1, mean: 0.22, label: 'Fog', fog: 1 },
    heat: { cloud: 0.02, rain: 0, wind: 0.1, temp: 7, mean: 1.2, label: 'Heatwave' },
    windy: { cloud: 0.4, rain: 0, wind: 1.0, temp: -1, mean: 0.3, label: 'Windy' },
  };
  // which states naturally follow which (others are possible but rarer)
  const NEXT = {
    clear: ['clear', 'partly', 'heat', 'windy', 'fog'],
    partly: ['clear', 'overcast', 'windy', 'partly'],
    overcast: ['drizzle', 'rain', 'storm', 'partly', 'fog'],
    drizzle: ['rain', 'overcast', 'partly'],
    rain: ['drizzle', 'storm', 'overcast', 'deluge'],
    storm: ['rain', 'deluge', 'overcast'],
    deluge: ['storm', 'rain'],
    fog: ['clear', 'partly', 'overcast'],
    heat: ['clear', 'heat', 'partly', 'storm'],
    windy: ['partly', 'clear', 'overcast', 'storm'],
  };
  const SEVERE = { storm: 1, deluge: 1 };

  class Weather {
    constructor(sim) {
      this.sim = sim;
      this.climate = sim.biome.climate;
      this.state = 'clear';
      this.timeLeft = 0.6;          // days
      this.next = 'partly';
      this.warned = false;
      // smoothed values
      this.cloud = 0.1; this.rain = 0; this.wind = 0.2; this.windDir = 1; this.fog = 0;
      this.tempOffset = 0; this.tempNoise = 0;
      this.temp = 15;
      this.precipSnow = false;
      this.droughtDays = 0;
      this.forced = null;
      this.lightning = null;        // {x, t, path}
      this.clouds = [];
      this.rainCarry = 0;
      this.stormCount = 0;
      this.warnLead = 0.12;
    }

    get def() { return WS[this.state]; }
    label() {
      if (this.def.rain > 0 && this.precipSnow) return this.state === 'storm' || this.state === 'deluge' ? 'Blizzard' : 'Snow';
      return this.def.label;
    }

    seasonalTemp(dayF) {
      // temps[] are season mid-points; interpolate smoothly around the year
      const t = this.climate.temps;
      const pos = (dayF / AS.SEASON_DAYS) - 0.5;
      const i = Math.floor(pos), f = pos - i;
      const a = t[((i % 4) + 4) % 4], b = t[(((i + 1) % 4) + 4) % 4];
      return AS.lerp(a, b, AS.smooth(f));
    }
    annualMean() { const t = this.climate.temps; return (t[0] + t[1] + t[2] + t[3]) / 4; }

    // temperature at a depth (cells below the ground line)
    tempAt(depth) {
      if (depth <= 0) return this.temp;
      const time = this.sim.time;
      const daily = this.seasonalTemp(time.dayFloat) + this.tempOffset * 0.5;
      const mean = this.annualMean();
      const slow = mean + (daily - mean) * Math.exp(-depth / 140);
      return slow + (this.temp - daily) * Math.exp(-depth / 14);
    }

    pickNext(rng) {
      const season = this.sim.time.season;
      const r = this.climate.rain[season], s = this.climate.storm[season], hum = this.climate.humidity;
      const w = {
        clear: (1 - r) * 1.2, partly: 0.6, overcast: 0.3 + r * 0.6, drizzle: r * 0.6, rain: r,
        storm: r * s * 2.4, deluge: r * s * 0.7, fog: (season >= 2 ? 0.25 : 0.08) * hum,
        heat: season === 1 ? (1 - hum) * 0.35 : 0.02, windy: 0.15,
      };
      if (this.sim.events && this.sim.events.droughtDays > 0) { w.drizzle *= 0.1; w.rain *= 0.1; w.storm *= 0.3; w.deluge *= 0.1; w.heat *= 3; }
      const near = NEXT[this.state] || [];
      for (const k in w) w[k] *= near.includes(k) ? 1 : 0.18;
      return rng.weighted(w);
    }

    force(state, days) {
      this.state = state;
      this.timeLeft = days ?? WS[state].mean;
      this.next = this.pickNext(this.sim.rand);
      this.warned = SEVERE[this.next] ? false : true;
      if (SEVERE[state]) this.stormCount++;
      AS.bus.emit('weather', { state, forced: true });
    }

    update() {
      const sim = this.sim, time = sim.time, rng = sim.rand;
      const dtDay = 1 / AS.DAY_TICKS;
      this.timeLeft -= dtDay;
      if (this.timeLeft <= 0) {
        const prev = this.state;
        this.state = this.next;
        this.timeLeft = Math.max(0.06, rng.exp(WS[this.state].mean));
        this.next = this.pickNext(rng);
        this.warned = false;
        if (SEVERE[this.state]) this.stormCount++;
        if (prev !== this.state) AS.bus.emit('weather', { state: this.state, prev });
      }
      // early warning for severe weather
      const lead = this.warnLead * (sim.colony && sim.colony.has('weatherSense') ? 2.5 : 1);
      if (!this.warned && SEVERE[this.next] && this.timeLeft < lead) {
        this.warned = true;
        AS.bus.emit('storm-warning', { state: this.next });
      }

      // smooth the visible parameters toward the state's targets
      const d = WS[this.state];
      const k = 0.0025;
      this.cloud += (d.cloud - this.cloud) * k;
      this.rain += (d.rain - this.rain) * k * 1.4;
      this.wind += (d.wind - this.wind) * k;
      this.fog += ((d.fog || 0) - this.fog) * k;
      this.tempOffset += (d.temp - this.tempOffset) * 0.0008;
      if ((time.tick & 63) === 0) {
        this.tempNoise = AS.clamp(this.tempNoise + rng.range(-0.35, 0.35), -3.5, 3.5);
        if (rng.chance(0.01)) this.windDir = -this.windDir;
      }
      const diurnal = this.climate.diurnal * Math.sin(((time.hour - 9) / 24) * Math.PI * 2);
      const evOff = sim.events ? sim.events.tempShift : 0;
      this.temp = this.seasonalTemp(time.dayFloat) + diurnal * (1 - this.cloud * 0.5) + this.tempOffset + this.tempNoise + evOff;
      this.precipSnow = this.temp < 0.8 && this.climate.snow !== false;

      // drought tracking
      if (this.rain > 0.1) this.droughtDays = Math.max(0, this.droughtDays - dtDay * 6);
      else this.droughtDays += dtDay * (this.temp > 20 ? 1.2 : 0.6);

      this.updateClouds();
      this.precipitate();
      this.updateLightning();
    }

    // Spawn real water / snow cells on the ground.
    precipitate() {
      if (this.rain < 0.02) return;
      const sim = this.sim, world = sim.world, W = world.W, rng = sim.rand;
      const rate = this.rain * this.rain * (W / 100) * 2.2 * (this.precipSnow ? 0.5 : 1);
      this.rainCarry += rate;
      let n = Math.floor(this.rainCarry);
      this.rainCarry -= n;
      const mat = world.mat;
      while (n-- > 0) {
        const x = rng.int(W);
        const y = world.colTop(x) - 1;
        if (y < 1) continue;
        const i = y * W + x;
        if (mat[i] !== M.AIR) continue;
        if (this.precipSnow) world.set(i, M.SNOW, 0);
        else world.set(i, M.WATER, rng.int(2));
      }
    }

    updateClouds() {
      const sim = this.sim, W = sim.world.W, rng = sim.rand;
      const target = Math.round(3 + this.cloud * 20);
      if (this.clouds.length < target && rng.chance(0.02)) {
        const big = this.cloud > 0.7;
        this.clouds.push({
          x: this.windDir > 0 ? -80 : W + 80, y: rng.range(8, sim.world.surfBase * 0.42),
          sprite: rng.int(16), scale: big ? rng.range(1.3, 2.2) : rng.range(0.7, 1.4),
          speed: rng.range(0.6, 1.4),
        });
      }
      if (this.clouds.length === 0 && target > 0) {
        for (let n = 0; n < target; n++) {
          this.clouds.push({ x: rng.range(-50, W + 50), y: rng.range(8, sim.world.surfBase * 0.42), sprite: rng.int(16), scale: rng.range(0.8, 1.6), speed: rng.range(0.6, 1.4) });
        }
      }
      const v = (0.01 + this.wind * 0.06) * this.windDir;
      for (const c of this.clouds) c.x += v * c.speed;
      if (this.clouds.length > target + 2 && rng.chance(0.01)) {
        // let one drift away: remove one that is off-screen
        const idx = this.clouds.findIndex((c) => c.x < -100 || c.x > W + 100);
        if (idx >= 0) this.clouds.splice(idx, 1);
      }
      this.clouds = this.clouds.filter((c) => c.x > -200 && c.x < W + 200);
    }

    updateLightning() {
      const sim = this.sim, rng = sim.rand;
      if (this.lightning) {
        this.lightning.t -= 1;
        if (this.lightning.t <= 0) this.lightning = null;
      }
      const L = WS[this.state].lightning || 0;
      if (!L || this.precipSnow || this.lightning) return;
      if (rng.chance(0.0016 * L * this.rain)) this.strike(rng.int(sim.world.W));
    }

    strike(x) {
      const sim = this.sim, world = sim.world, rng = sim.rand;
      const gy = world.colTop(x);
      const path = [];
      let px = x + rng.range(-40, 40), py = 0;
      const steps = 14;
      for (let s = 0; s <= steps; s++) {
        const t = s / steps;
        path.push([AS.lerp(px, x, t) + (s < steps ? rng.range(-6, 6) : 0), AS.lerp(py, gy, t)]);
      }
      this.lightning = { x, y: gy, t: 14, path };
      AS.bus.emit('lightning', { x, y: gy });
      // fulgurite: fused sand at the strike point
      for (let k = 0; k < 6; k++) {
        const yy = gy + k, i = yy * world.W + x;
        if (world.inb(x, yy) && world.mat[i] === M.SAND) world.set(i, M.ROCK, 0);
      }
      if (sim.nest && sim.nest.entrances.some((e) => Math.abs(e.x - x) < 60)) AS.story.event(sim, 'Lightning struck near the nest!', { kind: 'bad', icon: '⚡', x, y: gy });
      if (sim.colony) sim.colony.lightningAt(x, gy);
      if (sim.creatures) sim.creatures.lightningAt(x, gy);
    }

    // evaporation helpers used by physics
    evapSoil() {
      const sun = this.sim.time.daylight * (1 - this.cloud * 0.8);
      return AS.clamp((this.temp - 2) / 28, 0, 1.3) * (0.08 + sun * 0.5) * (1 - this.climate.humidity * 0.4) * (this.rain > 0.05 ? 0 : 1);
    }
    evapWater() {
      return this.evapSoil() * 0.004;
    }
  }
  AS.Weather = Weather;
})(window.AS);
