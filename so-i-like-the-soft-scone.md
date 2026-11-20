# Plan: Ant Colony → native C++ Visual Studio game (SFML 3), God section removed

## Context
The game currently runs as HTML/JavaScript inside an Edge app window (`game/`, ~7,000 lines, 20 JS modules). You want a **real Visual Studio C++ project that compiles to a native .exe**, with no browser layer, and with the **God section removed**. Later, the lighting and graphics get richer.

Approach:
1. Port the existing, working game faithfully: every feature except God tools, checked side by side against the web version.
2. Then add four graphics upgrades.

The web version is kept frozen as the reference.

## Decisions (confirmed by you)
| Topic | Decision |
|---|---|
| Language / library | C++20 + **SFML 3.0.x** (pinned). Chosen for built-in GLSL shaders, RenderTextures, blend modes and TTF text. Dependencies come via vcpkg manifest mode. |
| Project type | Classic **AntColony.sln** with `.vcxproj` files (MSBuild), x64, Debug + Release |
| Install | **You install Visual Studio Professional yourself.** Claude verifies the install afterwards. |
| UI | Custom-drawn, **same look as today** (cream cards, Georgia/Segoe UI, green banner, toolbar, side panel) |
| Icons | Emoji are replaced by **hand-made pixel-art icons** |
| Fonts | Windows system fonts (Georgia, Segoe UI) with a fallback chain; not bundled |
| God removal | Everything you used to summon weather or events goes. Kept: the **random events on/off** setting and all manager tools. |
| Extras | **Import old web saves** (`.antsave`). Same-seed determinism was not requested, but the world generator is ported exactly anyway: the importer needs it (see §5). |
| Web version | Moved to `web-prototype/` and left frozen. It keeps its god tools. |
| Reference files | Screenshots, zip and the old `.lnk` move to `reference/` |
| Layout | `Project ANTs/AntColony/` in this repo |
| Order | Faithful port first (M0–M6), then graphics (G1–G4) |
| Graphics | **Always enhanced**. No Classic/Enhanced switch, but an automatic fallback if shaders can't run. |
| Window | **Remembers last size, position and fullscreen state** (first run starts maximized). F11 toggles borderless fullscreen. UI follows Windows DPI scaling. |
| Dev test keys | Allowed **only in Debug builds or with `--dev`** (force weather, scrub time of day) |
| Git | Branch `native-port`. Commit and push at each milestone **only after your OK**. Merge to main when the port is complete (M6). |
| Shortcut | When done, the Desktop **"Ant Colony" opens the C++ .exe only** |
| Test data | Reference data generated from the web version is committed. Your exported colony save is used locally to test the importer (gitignored). |

## Step 0: What you do first
1. **Export your colony**: open the Desktop shortcut → Continue → Panel → Game → **Export save file**. This saves `ant-colony-<SEED>-day<N>.antsave` to Downloads. Do this before the folder move, because Edge's save storage may not follow the files.
2. **Install Visual Studio Professional** with the Visual Studio Installer:
   - Workload: **"Desktop development with C++"**.
   - Under *Installation details*, make sure these are ticked: **MSVC v14x x64/x86 build tools**, **Windows 11 SDK**, **vcpkg package manager**.
   - Nothing else is needed. No CMake workload, no .NET.
3. Tell me when both are done.

## M0: Toolchain + restructure
- **Verify the install with vswhere** (`-products *` covers Professional):
  - Native-desktop workload present.
  - `Microsoft.VisualStudio.Component.Vcpkg` present.
  - MSBuild path found.
  - Toolset found.
- **Set up vcpkg:**
  - `vcpkg integrate install`.
  - In `AntColony/`, run `vcpkg new --application`. The bundled vcpkg needs a git-registry baseline.
  - `vcpkg.json`: `sfml` (graphics feature), `zlib`, `nlohmann-json`.
  - Pin SFML 3.0.x via `overrides`.
  - Add `static_assert` on the SFML version.
- **Solution `AntColony/AntColony.sln`, 3 projects sharing `Directory.Build.props`:**
  - **AntSim** (static lib, no SFML): core, sim, io.
  - **AntColony** (Windows exe): app, render, ui, platform.
  - **AntTests** (console exe): headless tests and benchmarks. Gives Claude clean exit codes.
  - Shared settings: C++20, `/utf-8`, `/fp:precise`, W4, `$(DefaultPlatformToolset)`, output to `bin\x64\<Config>`.
  - The exe gets an icon resource and a manifest (PerMonitorV2 DPI).
- **Scripts:**
  - `tools/build.ps1`: finds MSBuild via vswhere and builds the .sln.
  - `tools/test.ps1`: builds and runs AntTests.
  - `tools/publish.ps1`: copies the Release build to `AntColony/dist/`.
- **Restructure (on branch `native-port`):**
  - `git mv game web-prototype`.
  - Screenshots, zip and `.lnk` → `reference/`.
  - Repoint `tools/serve.ps1` and `install-shortcut.ps1` to `web-prototype` (re-run the shortcut script so your current shortcut keeps working).
  - Copy the icons into `AntColony/assets/`.
  - Add `.gitignore` entries (`.vs/`, `bin/`, `obj/`, `vcpkg_installed/`, `dist/`, `*.user`, local fixtures).
  - Add `.gitattributes` (binary for `*.antsave`/png/ico/zip).
- **Gate:**
  - Debug and Release both build.
  - AntTests exits 0 (the RNG hash matches the JS value).
  - `AntColony.exe --smoke out.png` opens an SFML window, draws a gradient and Georgia text, compiles a test shader and writes a PNG.
  - The log shows the AMD OpenGL driver.

## C++ architecture (`AntColony/src`)
| Web module | C++ |
|---|---|
| core.js | `core/Rng` (exact sfc32 + cyrb128 + fork/weighted, plus OS-seeded `FastRng`), `core/Noise` (exact Perlin), `core/Hash`, `core/Color`, `core/JsMath` (JS rounding, int32 wrap, typed-array store semantics), `core/Grid` |
| materials.js, data.js | `sim/Materials` (256-entry tables, `MAT_OOB` sentinel), `sim/Data` (biomes, species, creatures, upgrades, chambers, weather states, event table, roles) |
| world.js | `sim/World`, `sim/WorldGen` |
| plants.js | `sim/Plants`, `sim/PlantArt` (flora raster stays in the sim, because its bounds decide where food drops) |
| weather.js / physics.js | `sim/Time`, `sim/Weather`, `sim/Physics` (`Math.random` replaced by `sim.fast`) |
| nest.js / nav.js | `sim/Nest`, `sim/Nav` (BFS fields recomputed **per tick**, one field every 4 ticks, so behaviour no longer depends on frame rate) |
| ants.js / colony.js | `sim/Ant`, `sim/AntBehavior`, `sim/Colony`. Sprites move to `render/AntSprites`. |
| creatures.js / events.js / story.js | `sim/Creatures`, `sim/Events` (**no `trigger`**), `sim/Story` (chronicle + StoryKeeper). The Director moves to `app/Director`. |
| sim.js | `sim/Sim` (same construction order and tick order as the JS), `sim/SimEvents` (outbox), `sim/Commands` |
| save.js | `io/Gzip`, `io/SaveContainer`, `io/SaveNative`, `io/ImportWeb`, `platform/Paths` |
| render.js | `render/Renderer`, `Camera`, `Lut`, `WorldView`, `Sky`, `Clouds`, `Backdrop`, `WeatherFx`, `Effects`, `Markers`, `Overlays`, `EntityDraw`, `Draw2D`, `IconAtlas` + `IconArt`, `Screenshot` |
| ui.js / input.js / main.js | `ui/Theme`, `Fonts`, `TextLayout`, `Ui` (immediate-mode widgets), `Hud`, `Panel`, `Inspector`, `Tooltip`, `Menu`, `Graph`; `app/Game`, `Input`, `Settings`, `CommandLine`, `main.cpp`; `platform/FileDialog` (IFileDialog), `platform/Win32` |

**Key design rules**
- **Grid safety.** Every per-cell array has a guard band of 8·W+16 sentinel cells before and after it. Indices stay `y*W+x`, the same as JS and the save format. This reproduces the JS "out of bounds = undefined" behaviour safely: the code reads up to 6 rows away. Debug builds bounds-check and verify the guard bands.
- **Sim/presentation split.** The sim pushes `SimEvent`s (Story, Banner, WeatherChanged, StormWarning, Lightning, Effect, AntDied, CellDug) into an outbox, which the presentation drains each frame. This replaces the JS bus and the direct `sim.renderer` pushes.
  - Selection, follow and the Director live in `Game` and use entity **ids**, not pointers.
  - Player actions go only through `Commands`: designate, placeChamber, buyUpgrade, priorities, soldier ratio, auto-plan, expand, plug, random-events toggle. **No god commands exist.**
- **Entities.** Stable ids plus `unique_ptr` storage. `carryRef`, `target` and `carry` become ids. String states become enums with name tables (used by import).
- **Free performance fixes.** A cached alive count replaces the O(n²) `population` getter. The planned-cell list is deduplicated. `computeAll` runs once.

## God-section removal (what is NOT ported)
- **Toolbar tools:** water, food, soil, rock, excavate, creature, lightning, along with their hotkeys G/F/N/K/E/Z/L, option chips and cursor previews.
- **World tab:** the "Weather (god)" buttons, the snow hack, the "Events (god)" buttons, and `Events.trigger`.
- **Help text and README:** the God lines.
- **Kept, because the simulation uses them itself:** `Weather.force/strike`, `Creatures.spawn`, all event functions, and the **Random events on/off checkbox**.

## Rendering (SFML 3, phase 1 = identical pixel look)
- **World:**
  - The CPU builds the visible world in an RGBA buffer, a line-for-line port of `buildView`: the LUT, water shimmer and plan/moisture/trail overlays.
  - Ants, brood and creatures are plotted into the same buffer.
  - **Night tint is done on the CPU** above the ground line.
  - The buffer is uploaded into one persistent `sf::Texture` and drawn with nearest filtering over the sky. JS's ABGR uint32 values already match SFML's RGBA byte order.
- **Sky and backdrop:**
  - Sky gradient, stars and sun/moon use vertex arrays, with radial glows built from triangle fans.
  - Pixel cloud atlas.
  - The two parallax backdrop layers are pre-rendered into RenderTextures that reach below the lowest valley.
- **Effects:** rain and snow particles, lightning bolt (layered strokes until bloom arrives in G3), flash, fog, splash/ring/soul effects.
- **Markers and overlays:** stacked marker pills with pixel icons; queen crown and glow; creature name tags with HP bars; brush and chamber previews; selection ring.
- **Pass structure** (scene RenderTexture, then overlays/UI) is set up from day one, so the G phases add shaders without rewrites.

## UI toolkit
- **Immediate-mode `ui::Context`.** Hit-testing uses z-ordered layers: tooltip, menu, panel, HUD, world. `wantsMouse` stops clicks falling through to the world.
- **Widgets:** card (rounded, soft shadow), button variants, slider, checkbox, tab bar, text field (seed input, clipboard paste), dropdown, collapsible, scroll area, tooltip, rich text with `<b>`/`<i>`/colour and inline icons, and tweens for fades.
- **Text:** glyph-run layout on `sf::Font` with letter spacing, wrapping and caching.
- **Fonts:** loaded from `C:\Windows\Fonts`. Fallbacks: Georgia → Palatino → Times; Segoe UI → Arial; finally a built-in pixel font.
- **Icons:** about 60 16×16 pixel icons covering tools, weather, chambers, story events and HUD buttons. You approve them on an `--icon-sheet` PNG.
- **Screens rebuilt (minus god):**
  - Colony card and clock card (with the Director and Roles buttons), scout/director badges and the roles legend.
  - Clickable 📍-style notices (with a pixel pin), the banner sign, and the toolbar (LOOK: Inspect; MANAGE: Dig tunnel / Chamber / Cancel plan; Panel) with tool options.
  - Tooltip, inspector with Follow, and the FPS counter.
  - Panel tabs: Colony, Story, Manage, Upgrades, World (stats, **random-events toggle**, views), and Game (save / export / import / menu / FPS / slow-down / help).
  - Menu: Continue, Play this world, Roll another, New world settings, Import.
- **Input:**
  - Pan, zoom-at-cursor, and keys H/P/M/T/R/O/V/I/B/C/X/Space/Tab/Esc/F11/1–6.
  - Character keys are read from text input, so they work on a Danish keyboard.
  - When the window is minimized the game pauses and autosaves.

## Saves
- **Format:** same container as the web version, `gzip([u32 BE json length][4 zero bytes] + JSON + binary tail)`. Native saves are `v:2` and also store `shade`, the fast-RNG state and transient fields.
- **Location:** `%APPDATA%\AntColony\`, holding `autosave.antsave` + `.prev` backup + `autosave.info.json` (for Continue), `settings.json` (window position/size/fullscreen, slow-down setting) and `logs/`.
- **Autosave:** every 2 minutes and when minimized, written on a background thread with an atomic replace. Synchronous on close.
- **Export/Import:** use Windows file dialogs.
- **Web `.antsave` importer:**
  1. Unpack (detect gzip via the 1F 8B magic) and validate.
  2. Regenerate terrain and plants from the seed using the exact world generator. This restores `shade`, which the web save never stored; it is why the generator must match the JS one exactly.
  3. Overwrite the grid arrays.
  4. Rebuild `chamberMap` and the planned list from the flags.
  5. Map ants by their `antKeys` names and brood by id.
  6. Map the chronicle's emoji to pixel icons using the full 70-glyph table.
  7. Restore the story keeper.
  8. Recompute nav.
  9. Immediately re-save in the native format.

## Milestones (each ends with a gate and your OK before commit + push)
- **M0: Toolchain + restructure.** Covered above.
- **M1: Core, world generation and static render.**
  - Ports: RNG, noise, materials/LUT, data, world gen, plants and all 12 plant-art functions, nest founding, the sky/backdrop/clouds/world renderer.
  - Result: a world viewer.
  - **Gate:** terrain, plants, nest plan, flora (all 4 seasons) and LUT match the JS reference **exactly** (hashes for 12 seed/biome cases). Screenshots match the web version.
- **M2: Time, weather and physics.** Rain, floods, snow, lightning, seasons, night tint.
  - **Gate:** physics soak run with no NaNs and intact guard bands; a deluge floods and then drains; a tick-rate benchmark.
- **M3: Nest, nav, ants and colony.** Includes role pips/colour view and the crown.
  - **Gate:** full world+colony construction matches the JS reference exactly. Behaviour stats fall within the web version's bands. Stuck/oscillating ants are under 5% (moves vs unique cells test). At least 2,400 ticks/s at 32× with a mid-size colony.
- **M4: Creatures, events, story, Director, markers.**
  - **Gate:** raids resolve, birds and moles leave, spiders and centipedes leave the map, story events fire.
- **M5: UI, input, menu, saves, importer, icon sheet.**
  - **Gate:** save→load round trip is byte-identical and keeps running identically. Your exported colony imports and plays. Panel and menu screenshots match the web version side by side. You try it.
- **M6: Parity sign-off.**
  - Feature checklist (README, `ui.js`, `input.js`, minus god).
  - Performance hardening and `publish.ps1`.
  - **Desktop shortcut → `AntColony/dist/AntColony.exe` (C++ only).**
  - README rewritten without god.
  - Merge `native-port` → main and tag `v1.0-native`.
- **G1: Day/night and weather lighting** shader: warm sunrise/sunset, moonlight, storm darkness, lightning lighting up the scene. Uses a per-cell meta texture built in the same CPU loop.
- **G2: Underground mood:** ambient occlusion, depth falloff, light leaking in from entrances, warm royal/nursery glow. Ants and brood are kept readable with a minimum brightness.
- **G3: Glow and bloom:** emissive pass (sun, lightning, crown, wet glints), then a multi-level blur added back.
- **G4: Water and particles:** water shader (shimmer, sky reflection) and a particle system (splashes, digging dust, falling leaves, snowflakes, sparks).
- **Graphics notes:** always on; the Classic path is used only as an automatic fallback if shaders fail. Budget: at most 4 ms GPU per frame at 1080p on the Vega iGPU. Shaders are GLSL 120, because SFML uses a compatibility context.

## Verification
- **JS reference data.** Generated from the frozen `web-prototype` through the browser-pane test server (`.claude/launch.json` "antsim") with a pasted harness. Prototype files are not edited. Contents:
  - world/colony hash checkpoints per seed and biome;
  - behaviour stats per day;
  - `.antsave` fixtures, committed to `AntColony/tests/golden` and `tests/fixtures`.
  - Your own save is used only locally.
- **`AntTests.exe`** (`--all/--golden/--soak/--behavior/--save/--import/--bench`) checks invariants:
  - valid materials, intact guard bands, no NaN;
  - chamberMap and planned-list consistency;
  - brood and carry references valid; unique ids;
  - stuck-ant rate;
  - creatures leave, raids resolve, water drains, brood hatches by day 3;
  - save round trip and import;
  - ticks/s per subsystem.
- **`AntColony.exe`:**
  - `--shot out.png --seed S --biome B --tick T --cam x,y,z [--hud] [--tab story]` for screenshot comparisons (Claude reads the PNGs).
  - `--bench-render N` for frame-time stats.
  - `--icon-sheet` for icon approval.
  - Run via `Start-Process -Wait -PassThru`, plus the log file.
- **Debug builds:** bounds-checked; an extra AddressSanitizer configuration is used for soak runs.

## Risks and mitigations
- **SFML 3 API changes:** pin the version with a static assert and keep the API notes in `render/Sfml.h`.
- **vcpkg baseline:** use `vcpkg new --application`. If command-line MSBuild doesn't pick up vcpkg, import its props/targets explicitly.
- **Missing fonts:** fallback chain plus a built-in pixel font.
- **Out-of-bounds reads:** guard bands, Debug checks and ASan.
- **JS→C++ numeric differences:** JsMath helpers, double precision, stable sorts, ordered maps. If the reference hashes differ, port the fdlibm math functions (what V8 uses).
- **Behaviour drift** (new physics RNG, per-tick nav): compare statistically against the web runs, not tick-by-tick.
- **Text rendering:** FreeType will look slightly different from Edge; this is checked side by side.
- **OpenGL on the AMD iGPU:** confirmed in the M0 smoke test. GLSL 120 only, with startup compile checks and an automatic fallback.
- **Scope:** roughly 15k lines of C++. The milestone gates and the frozen prototype keep it on track.

## Critical reference files (after the move: `web-prototype/js/`)
`sim.js` (construction and tick order), `world.js` + `core.js` (exact world gen), `save.js` (format), `render.js` (look), `ui.js` (screens, minus god blocks at ui.js:25-31, 170-175, 511-523), `input.js` (minus god cases), `ants.js`, `colony.js`, `nav.js`, `physics.js`.

---

# Phase 3 (future): after G1–G4 are done and committed
*Added 2026-10-06 at your request: a brainstorm, not decisions yet. When the G stages are finished, we go through this list together (Q&A), you pick what to build and in what order, and it becomes milestones like M0–M6, each with a gate and your OK before commit + push.*

Your goals for this phase:
1. Higher pixel density and resolution, and better graphics quality overall.
2. Better pathways and pathfinding.
3. More simulation depth, focused on **survival** and on **managing and guiding the colony**.
4. A walkthrough of how the game works: what the colony needs to survive, and how you steer it.

## 1. Pixel density, resolution, graphics quality
**Options for more detail (they can be combined):**
- **A. A finer simulation grid** (for example 2× cells each way: 2560×1280 instead of 1280×640). This gives real detail: thinner tunnels, finer soil grains, smoother water.
  - Cost: about 4× the cells, so physics, navigation and saves get ~4× heavier. The multi-core work covers part of that. Ant and creature sizes, chamber sizes and tunnel widths all need rescaling.
  - Old saves: convert by upsampling.
- **B. Sub-cell rendering, same simulation grid.** Each cell is drawn as 2×2 or 4×4 texels from per-material micro-textures (grains in sand, pebbles in gravel, fibres in roots, clay streaks). Tunnel and chamber walls are smoothed with marching-squares outlines and get a soft rim, so they stop looking stair-stepped. Water gets a smooth surface line.
  - The simulation stays as it is. This is mostly shader and texture work.
- **C. Higher-detail entities.** Ant, brood and creature sprites at 2× resolution with animation frames: leg cycles, antennae, mandibles opening, carrying poses. Smoother movement through sub-cell positions with interpolation between ticks. Plants with more detail and wind sway.
- **D. Quality settings.** A Graphics menu:
  - Low / Medium / High / Ultra presets;
  - render scale;
  - MSAA level;
  - effect toggles (bloom, particles, lighting detail);
  - frame-rate cap / V-Sync;
  - full UI scaling for 1440p and 4K.
  - Auto-detect on first run (your laptop's iGPU vs your desktop).
- **E. Camera.** Smooth zoom with more zoom levels; a closer zoom for the 2× sprites; optional depth-of-field on the parallax layers.

Suggested route: **B + C + D first** (big visual gain, no simulation risk). **A** later, if more detail is still wanted, as its own milestone with performance gates.

## 2. Pathways and pathfinding
**What exists now:** BFS flow fields per goal (one field recomputed every 4 ticks), pheromone trails, and stuck/oscillation tests.

**Ideas:**
- **Incremental fields.** Repair only the changed part of a field when cells are dug, collapse or flood, instead of recomputing whole fields. Ants react at once and it's cheaper.
- **Hierarchical navigation.** A chunk-level graph (32×32) for long trips plus local flow fields. Scales to a bigger grid (option 1A) and to many more ants.
- **Traffic-aware costs.**
  - Busy tunnels cost more, so ants spread over alternative routes.
  - Two-way lanes (keep right), yielding and passing in narrow tunnels, no head-on deadlocks.
  - Ants carrying loads get priority.
- **Danger-aware costs.** Avoid flooded or flooding tunnels, cave-in risk, predators, and the surface during storms or at night (species-dependent).
- **Natural movement.** Path smoothing, momentum, wall-following, small detours. Fewer robotic grid moves.
- **Surface trail networks.** Worn foraging paths become visible "ant highways" that persist and get reused. Ants remember good food sites and the routes to them.
- **Better tunnel building.**
  - Ants widen busy tunnels and dig ramps instead of sheer shafts.
  - They add bypass loops around chokepoints and drainage sumps below chambers.
  - They dig deeper winter chambers before the cold.
- **Readable for you.** Overlays for traffic heatmap, route of the selected ant (where it's going and why), bottlenecks, and unreachable places ("this chamber has no connection").
- **Tests.** Extend the stuck/oscillation test with throughput benchmarks (food delivered per hour), deadlock detection and long soak runs.

## 3. Survival: what the colony needs
Make the colony's needs explicit and visible, so survival is something you manage, not luck.

**Needs model** (each one a gauge, with causes and effects):
- **Food:**
  - Sugar (energy for workers) and protein (brood growth, the queen laying).
  - "Days of food left" at current consumption.
  - Spoilage: damp granaries grow mould, so dry storage matters.
- **Water / humidity:** brood dries out in dry soil and drowns or moulds in wet soil. There is an ideal moisture band per species.
- **Temperature:**
  - Brood develops fastest in a warm band.
  - Ants move brood up toward the warm topsoil by day and down at night or in heat, as real ants do.
  - Winter diapause: the colony slows down and lives off its stores.
- **Space:** crowding slows work, raises stress and spreads disease; the nest must grow with the population.
- **Safety:**
  - Defenders vs threats (spiders, centipedes, raiders).
  - Entrance count vs defensibility.
  - Plugging before storms.
- **Hygiene:** a midden far from the brood and granaries; corpses removed; disease or fungus outbreaks if neglected.
- **Queen health:** age, nutrition, a protected royal chamber. Her loss is the main failure condition (or a rescue path: some species can adopt a new queen).

**Colony life cycle and goals:**
- **Stages:** founding (queen alone) → first workers → growth → maturity → **nuptial flight** (alates) as the big seasonal goal. A successful flight "seeds" new colonies: a score, or unlocking the next world.
- **Seasons with stakes:** stock food in summer and autumn; survive winter; spring restarts the cycle.

**More pressure (optional, with difficulty settings):**
- rival colonies with territory on the surface (border skirmishes, wars, raids for brood);
- droughts that need deeper water access;
- floods that need drainage planning;
- predators that learn where the entrances are.

**Species differences that matter:** harvesters store seeds; carpenter ants need wood; fire ants raft in floods; wood ants build thatch mounds that keep warmth; aphid herding for honeydew; fungus farming for leafcutters (a new species).

## 4. Managing and guiding the colony (player tools)
- **Colony needs panel.** One screen answering "what does my colony need right now?": the gauges from section 3, each with a trend arrow, the cause, and a one-click fix where possible.
- **Workforce allocation.** Sliders or percentages for forage / dig / nurse / defend / clean, with "auto" per task (the current priorities, made clearer). Show idle and busy counts.
- **Zones you paint:**
  - forage zones and no-go zones on the surface;
  - storage zones (which chamber stores what);
  - nursery temperature zones.
- **Policies / rules (automation):**
  - "When a storm warning comes, recall foragers and plug the entrances."
  - "Keep N days of food in reserve before expanding."
  - "Move brood to the warmest chamber at night."
  - "Soldiers patrol the entrances at night."
- **Orders:** recall all, rally soldiers to a point, evacuate a flooding chamber, emergency dig (drain or escape tunnel).
- **Building plans:** a blueprint queue (tunnels, chambers, drainage sumps, ventilation shafts), with cost and time estimates and a priority order.
- **Alerts with actions.** Every warning ("Granary 2 is getting damp", "Larvae are starving") comes with a suggested fix and a jump-to button.
- **Prediction overlays:** flood risk, cave-in risk, temperature, humidity, danger, foraging range.

## 5. Walkthrough, teaching and guidance
- **Interactive tutorial (first colony).** A guided first few days, step by step, with the relevant UI highlighted:
  - "Your queen has sealed herself in. She needs a dry chamber."
  - "Plan a tunnel to the surface."
  - "Your first workers are foraging. Watch the food gauge."
  - "Rain is coming: plug the entrances."
- **Advisor in the style of the reels.** A "field notes" naturalist voice (fits fieldnotes.sim) gives short, contextual tips at the right moment. It can be turned off and doesn't nag about the same thing twice.
- **Objectives and milestones.** Optional goals per day or season ("Store 50 seeds before autumn", "Raise 20 workers", "Survive your first storm", "Send out a nuptial flight"), with small rewards (food, upgrades, unlocks).
- **Colony Handbook (in-game encyclopedia):**
  - how ants live: castes, brood stages, needs, seasons;
  - each species' traits;
  - each creature and how to deal with it;
  - each need explained with what raises and lowers it.
  - Linked from tooltips ("learn more").
- **"Why?" explanations.** Click an ant and see what it's doing and why ("carrying a seed to Granary 1, the nearest with space"). Click a gauge and see its causes ("Food is falling: 40 ants eating, only 6 foraging, rain kept foragers home").
- **Difficulty and modes:**
  - Sandbox (no failure; today's game);
  - Survival (needs matter, the colony can die);
  - Scenarios (start in a drought, a flood plain, with a rival colony next door…).
- **Post-mortem.** When a colony dies, a short timeline of what went wrong, with a tip for next time.

## 6. Other ideas ("among other things")
- **Sound:** ambience (wind, rain, digging), event sounds, optional music; volume settings.
- **Statistics:** graphs over time (population, food, brood, deaths by cause) and a colony history page.
- **Photo mode** (fits "recording your own reels"): free camera, hidden UI, filters, high-resolution screenshots.
- **Steam-style achievements** (local).
- **Accessibility:** colour-blind-safe role colours, text size, key rebinding.

## 7. A progressive game: less sitting and watching, more managing *(your add-on, 2026-10-06)*
What you asked for: **many, many more upgrades**, **more walkthroughs**, **less sit-and-watch**, more managing to make the colony **survive and grow**, and a **more progressive** game.

**Active play loop.** Every few in-game hours there should be a meaningful decision.
- **Pressure that needs answers:** forecast weather, approaching threats, needs gauges drifting, seasonal deadlines.
- **Choices with trade-offs:** spend food on growth or on reserves; dig deeper (safer, colder) or wider (more room, more cave-in risk); more soldiers or more foragers.
- **Events that ask you to choose:** "A rival scout found your trail: fortify, relocate the entrance, or attack first?" Several answers, with real consequences.
- **Speed tools stay** (pause, fast forward), but the game itself creates the moments to act. The Director/slow-down already points at the moments that matter.

**Progression across a colony's life:**
- **Colony tiers.** Founding → Young colony → Established → Mature → Super-colony. Each tier unlocks:
  - new upgrades, chamber types and tools;
  - more ants (castes: minors, majors, repletes…);
  - new challenges (raids, droughts, rivals).
- **Research / discovery.** Ants "learn" from experience: surviving a flood unlocks *Flood engineering*; fighting spiders unlocks *Ambush tactics*; long foraging trips unlock *Trail memory*. Unlocks come from playing, not just spending food.
- **Meta progression across colonies.** Nuptial flights found new colonies in new worlds, carrying a few traits. Unlock species, biomes and scenarios by achieving goals. A colony "legacy" record (generations, best colonies).
- **Seasons as chapters.** Each season has its own goals and threats; a year is a full arc that ends in a nuptial flight and a score.

**Many, many more upgrades: a tech tree with branches** (first ideas; each needs balance testing):
- **Construction:**
  - packed walls → reinforced walls → clay-lined chambers (waterproof);
  - drainage sumps;
  - ventilation shafts (temperature and humidity control);
  - thatch mound (warmth);
  - entrance gates (faster plugging);
  - escape tunnels;
  - deep winter galleries;
  - pillar supports (no cave-ins in big chambers).
- **Foraging:**
  - longer trails;
  - trail memory;
  - recruitment boost;
  - seed harvesting;
  - honeydew (aphid herding) → aphid farms;
  - insect hunting parties;
  - scouts that find food further away;
  - night foraging;
  - food storage (dry granaries, no spoilage);
  - replete ants (living food storage).
- **Brood and population:**
  - faster brood development;
  - nurse efficiency;
  - temperature-managed nurseries;
  - larger egg batches;
  - queen longevity;
  - secondary queens (polygyny, species-dependent);
  - caste control (more majors or more minors);
  - alate production (for nuptial flights).
- **Defence:**
  - soldier caste → majors with big heads;
  - guard posts;
  - alarm pheromones (faster response);
  - acid / sting upgrades (species);
  - traps at the entrances;
  - nest camouflage (fewer raids);
  - counter-raids on rivals.
- **Survival and environment:**
  - weather sense → long-range forecast;
  - flood rafting (fire ants) / flood doors;
  - drought: deep water wells;
  - cold tolerance;
  - heat shafts;
  - disease resistance;
  - hygiene (antibiotic secretions);
  - undertaker efficiency.
- **Knowledge / management (player tools unlock through upgrades too):**
  - policies;
  - more priority slots;
  - zones;
  - the colony needs panel detail level;
  - forecast overlays;
  - statistics.
- Upgrades come in **tiers with prerequisites**, a visible tree screen, and costs beyond food (stored seeds, protein, workers' time, "discoveries").

**More walkthroughs and guidance** (adds to section 5):
- A **full guided campaign** for the first colony: the tutorial continues through the first year, one new system per chapter (food → digging → brood → weather → defence → seasons → nuptial flight).
- **Contextual mini-walkthroughs** the first time something happens (first flood, first raid, first winter, first full granary, first cave-in): a short "here's what's happening and what you can do" with the buttons highlighted.
- **A goals panel** always showing the next 1–3 goals for the current tier, with the "why" and a hint.
- **The help is part of the game:** the Handbook unlocks entries as you discover things; the advisor reacts to your colony's real state.

**Planning commitment.** As you asked, Phase 3 starts with a **dedicated, heavy brainstorming and planning round**, not a quick list:
- deeper research into real ant biology for mechanics;
- a design doc for the progression and needs systems;
- an upgrade tree drafted in full with costs;
- UI mock-ups (shown to you as screenshots or artifacts);
- the tutorial/campaign script;
- a balance plan;
- milestone splits with gates.

You review and approve it before any Phase 3 code is written.

## Planning round 1 (started 2026-10-07): survival and needs
- **Your answers:**
  - Survival and needs are planned deepest first; then management and upgrades, then guidance, then graphics and pathfinding.
  - Survival is the default mode, with an optional Sandbox mode.
  - The deliverable is a design document with mock-ups.
  - A fresh start is fine for saves (no conversion of old saves).
- **Design document:** "Colony Survival" (private page): https://claude.ai/artifact/9TpPWZYhwGTyyx45MBN2hp. It covers:
  - seven needs: Food (sugar and protein), Water, Warmth, Room, Safety, Hygiene, the Queen;
  - the colony year with a goal per season;
  - modes and failure, with a post-mortem;
  - six mock-ups;
  - new orders and upgrades;
  - milestones P1 to P6;
  - seven open questions (Q1 to Q7).
- **Next:** fold your answers to Q1–Q7 into the plan, then write the P1 to P6 milestones here in full before any code.

## How we'd go about it
1. When G4 is committed: the dedicated planning round from section 7 (research, design docs, upgrade tree, UI mock-ups, campaign script), with Q&A where you choose the features and the order from sections 1–7.
2. Write those up as milestones (P1, P2, …) with gates, the same way as M0–M6.
3. Simulation-changing work keeps the parity and determinism tests green and adds new ones: needs-model balance runs, survival soak tests, pathfinding throughput and deadlock tests.
