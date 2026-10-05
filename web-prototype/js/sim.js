'use strict';
// Sim: owns every subsystem and advances them one tick at a time.
(function (AS) {
  class Sim {
    constructor(opts = {}) {
      this.opts = opts;
      this.seed = (opts.seed || AS.randomSeed()).toUpperCase();
      const rng = new AS.RNG(this.seed);
      const biomeKeys = Object.keys(AS.BIOMES);
      this.biomeKey = opts.biome && AS.BIOMES[opts.biome] ? opts.biome : rng.pick(biomeKeys);
      this.biome = AS.BIOMES[this.biomeKey];
      const spRng = rng.fork('species');
      this.speciesKey = opts.species && AS.SPECIES[opts.species] ? opts.species : AS.pickSpecies(spRng, this.biomeKey);
      this.species = AS.SPECIES[this.speciesKey];
      const W = opts.W || 1280, H = opts.H || 640;

      // runtime randomness is seeded from the OS (true randomness), world shape from the seed
      this.rand = new AS.RNG(opts.randState || AS.cryptoState());

      this.world = new AS.World(W, H);
      AS.generateTerrain(this.world, rng.fork('terrain'), this.biome);
      let minS = 1e9;
      for (let x = 0; x < W; x++) minS = Math.min(minS, this.world.surf[x]);
      this.world.minSurf = minS;

      this.plants = new AS.Plants(this.world);
      this.plants.generate(rng.fork('plants'), this.biome);

      const startSeason = opts.startSeason ?? (rng.chance(0.75) ? 0 : 1);
      const startDay = startSeason * AS.SEASON_DAYS + (startSeason === 0 ? rng.irange(0, 3) : rng.irange(0, 4));
      this.startDay = startDay;
      this.time = new AS.Time(startDay * AS.DAY_TICKS + Math.round(7.2 * AS.HOUR_TICKS));
      this.weather = new AS.Weather(this);
      this.weather.state = rng.pick(['clear', 'partly', 'clear', 'overcast']);
      this.weather.next = this.weather.pickNext(this.rand);
      this.physics = new AS.Physics(this);
      this.events = AS.Events ? new AS.Events(this) : { mastDays: 0, droughtDays: 0, tempShift: 0, update() {} };
      if (AS.Nest) {
        this.nest = new AS.Nest(this);
        this.nest.foundColony(rng.fork('nest'));
      }
      if (AS.Nav) this.nav = new AS.Nav(this);
      if (AS.Colony) this.colony = new AS.Colony(this, opts);
      if (AS.Creatures) this.creatures = new AS.Creatures(this);
      if (this.nav) this.nav.computeAll();
      this.chronicle = [];
      if (AS.StoryKeeper && this.colony) this.storyKeeper = new AS.StoryKeeper(this);
      this.speedCap = 64;
      this.plants.update(this, 0);
    }

    get dayNumber() { return this.time.day - this.startDay + 1; }

    tick() {
      const t = this.time.tick;
      this.time.tick++;
      this.weather.update();
      this.physics.step();
      if (this.nest && (t % 30) === 0) this.nest.update();
      if (this.nav) this.nav.tick();
      if (this.colony) this.colony.update();
      if (this.creatures) this.creatures.update();
      if (this.storyKeeper && (t % 30) === 15) this.storyKeeper.update();
      if ((t % 30) === 0) this.plants.update(this, 30 / AS.DAY_TICKS);
      if (this.plants.drawnSeason !== this.time.season || (this.plants.dirty && (t % 120) === 0)) this.plants.render(this.time.season);
      this.events.update();
      // pheromone evaporation (sliced)
      if ((t & 7) === 0) this.decayPheromone(t >> 3);
      // spring thaw raises the water table a little
      if ((t % 600) === 0) {
        const s = this.time.season, d = this.time.dayOfSeason;
        this.physics.seasonalWT = s === 0 ? Math.round(18 * (1 - d / AS.SEASON_DAYS)) : s === 3 ? Math.round(10 * d / AS.SEASON_DAYS) : 0;
      }
    }

    decayPheromone(k) {
      const w = this.world, pher = w.pher, W = w.W;
      const y0 = Math.max(0, w.minSurf - 80), y1 = Math.min(w.H, w.surfBase + 60);
      const slices = 8, s = k % slices;
      const decay = this.colony && this.colony.has('trails') ? 0.985 : 0.97;
      for (let y = y0 + s; y < y1; y += slices) {
        const row = y * W;
        for (let x = 0; x < W; x++) {
          const v = pher[row + x];
          if (v > 0) pher[row + x] = v < 0.01 ? 0 : v * decay;
        }
      }
    }
  }
  AS.Sim = Sim;

  AS.drawWorldEntities = function (r, sim) {
    if (sim.colony) sim.colony.draw(r);
    if (sim.creatures) sim.creatures.draw(r);
  };
})(window.AS);
