# Ant Colony

A living, pixel-art ant farm for your desktop, inspired by the *ants.sim* and *fieldnotes.sim* reels.
Every world is randomly generated, the physics are real (soil, water, moisture, cave-ins), and random
events come from true randomness (your PC's crypto random source), so no two runs are the same.

It is a native Windows game written in C++20 with SFML 3. (The original browser version lives on,
frozen, in `web-prototype/`.)

## Starting the game

Double-click **Ant Colony** on your Desktop, or run `AntColony\dist\AntColony.exe`.

- The menu shows a random world playing in the background. **Play this world**, **Roll another
  random world**, or open **New world settings** to pick a seed, biome, ant species, start and season.
- **Continue saved colony** picks up where you left off. The game **autosaves** every two minutes,
  when you minimize the window and when you close it. The simulation pauses while minimized.
- **Import save** opens `.antsave` files: your own exports, and saves from the old browser version
  (they are converted to the new format; a web save that had lost its plants gets the world's
  plants back).
- The window remembers its size, position and fullscreen state. **F11** = borderless fullscreen.
- Saves, settings and logs live in `%APPDATA%\AntColony` (`autosave.antsave` plus the previous
  autosave as `autosave.antsave.prev`, `settings.json`, `logs\last.log`).

## What's simulated

- **Random worlds**: 6 biomes (meadow, forest edge, dry scrubland, Mediterranean hills, tallgrass prairie,
  tropical clearing), each with its own soil layers, rocks, roots, groundwater depth, plants and climate.
- **6 real ant species**, each with its own traits: Black Garden Ant, Mediterranean Harvester, Red Wood Ant,
  Carpenter Ant, Fire Ant (survives floods) and Red Harvester Ant.
- **Soil & water physics**: rain soaks into the ground, sand drains and clay doesn't, water flows into tunnels,
  springs seep in below the water table, wet or bone-dry sand caves in, and flowing water erodes the soil.
- **Weather & seasons**: day/night, spring → winter, temperature at every depth, clouds, rain, thunderstorms
  with lightning, deluges, snow, fog, heatwaves, droughts and cold snaps.
- **The colony**: the queen lays eggs; eggs become larvae, then pupae, then workers. Young ants nurse, older
  ants dig, the oldest forage. Ants lay pheromone trails, recruit nest-mates to food, carry soil out to build
  mounds, store seeds in granaries, carry the dead to the midden, and rescue brood from flooding chambers.
- **Wildlife & events**: wolf spiders, centipedes, raiding rival ants, birds, moles tunneling through the
  nest, earthworms after rain, dead insects, fruit falls and mast years. Random events can be switched
  off in *Panel → World*.
- **Story**: every notable moment (kills, floods, cave-ins, discoveries, first hatchlings, milestones) is
  announced with a marker in the world and kept in the *Story* tab chronicle. Click any notice with a pin
  to jump there; big moments can slow the game down so you don't miss them. The queen wears a glowing
  crown and every ant shows its job.

## Playing

You are the **colony manager**: you guide the colony, nature does the rest.

| Key | Action |
| --- | --- |
| WASD / arrows / right-drag | Pan (Shift = faster) |
| Mouse wheel, + / − | Zoom |
| Space | Pause |
| 1 – 6 | Speed 1× … 32× |
| Tab | Colony panel (stats, story, priorities, upgrades, world, game) |
| H | Hide the HUD (good for recording your own reels) |
| I | Inspect: click an ant, creature or soil; drag to pan |
| V | Follow the selected ant or creature |
| P / M / T | Plan, moisture and pheromone-trail views |
| R | Ant roles: coloured pips → full colour view → off |
| O | Director camera (follows the most interesting thing happening) |
| Esc | Clear the tool, selection and camera follow; with nothing to clear, open the menu |
| F11 | Borderless fullscreen |

**Manage**: B paints tunnels to dig · C places a chamber (nursery, granary, gallery, midden, royal) · X cancels
plans. *Panel → Manage* shifts the colony's priorities and lets it plan its own expansions.
Spend stored food on **upgrades** (packed walls, weather sense, soldiers, aphid herding, nuptial flights…).

## Building from source

Needs **Visual Studio 2026** with the *Desktop development with C++* workload and its **vcpkg** component.
SFML 3.0.2, zlib and nlohmann-json are fetched by vcpkg (manifest mode) on the first build.

```powershell
.\tools\build.ps1 -Config Release      # or Debug / All; -Rebuild for a clean build
.\tools\test.ps1 -Config Release       # build + run AntTests (add group names to run only those)
.\tools\publish.ps1                    # Release build -> AntColony\dist (exe + DLLs)
.\tools\install-shortcut.ps1           # Desktop shortcut to AntColony\dist\AntColony.exe
```

Or open `AntColony\AntColony.sln` in Visual Studio (projects: **AntSim** = the simulation and saves,
**AntColony** = the game, **AntTests** = tests and benchmarks).

The tests compare the simulation with reference data recorded from the browser version (world
generation and colony founding match it bit for bit), check physics, colony and wildlife behaviour,
saves (a native save loads back byte for byte and keeps running identically) and importing web saves,
and benchmark the tick rate. `AntTests.exe _sample` shows where the simulation spends its time.

### Useful command-line options

| Option | |
| --- | --- |
| `--seed S --biome B` | open that world directly (skip the menu) |
| `--load FILE` | open a `.antsave` |
| `--data DIR` | keep settings, saves and logs in DIR (for testing without touching your colony) |
| `--shot out.png` | render one frame off-screen and exit (`--size`, `--cam x,y,zoom`, `--run N`, `--weather KEY`, `--hud`, `--tab NAME`, `--menu`, `--select`, `--tool NAME`) |
| `--bench-render N` | with `--shot`: time N frames and log the stages (`--sample` adds a profile) |
| `--icon-sheet out.png` | save all pixel icons as a sheet |
| `--dev` | dev keys in Release builds: PageUp/PageDown scrub the clock, F6 next weather, F5 new world |

The full list is at the top of `AntColony/src/app/CommandLine.h`.

## Files

- `AntColony/`: the game (Visual Studio solution, sources in `src/`, tests in `tests/`)
  - `src/core` random numbers, noise, JS-exact maths · `src/sim` the simulation · `src/io` saves
  - `src/render` world rendering · `src/ui` HUD, panel and menu · `src/app` game loop, input, settings
- `web-prototype/`: the original browser version (frozen; it still has the old god tools)
- `tools/`: build, test, publish and shortcut scripts (`serve.ps1` serves the web prototype for comparisons)
- `reference/`: the reels' screenshots that inspired the look
