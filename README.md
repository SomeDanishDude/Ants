# Ant Colony

A living, pixel-art ant farm for your desktop, inspired by the *ants.sim* and *fieldnotes.sim* reels.
Every world is randomly generated, the physics are real (soil, water, moisture, cave-ins), and random
events come from true randomness (your PC's crypto random source), so no two runs are the same.

## Starting the game

Double-click **Ant Colony** on your Desktop. It opens in its own borderless Microsoft Edge window.
Nothing needs to be installed.

- The first time, **maximize the window**; Edge remembers the size after that. **F11** = true fullscreen.
- If the shortcut ever goes missing, run `tools/install-shortcut.ps1` again, or simply open `game/index.html`.
- The game **autosaves** every two minutes and when you close the window. Use **Continue** on the menu.
  *Panel → Game → Export save file* writes a backup `.antsave` file you can import later.
- The simulation pauses while the window is minimized.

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
  nest, earthworms after rain, dead insects, fruit falls and mast years.
- **Story**: every notable moment (kills, floods, cave-ins, discoveries, first hatchlings, milestones) is announced
  with a marker in the world and kept in the *Story* tab chronicle. Click any 📍 notice to jump there; big moments
  can slow the game down so you don't miss them. The queen wears a glowing crown and every ant shows its job.

## Playing

You are both **colony manager** and **god**.

| Key | Action |
| --- | --- |
| WASD / arrows / right-drag | Pan |
| Mouse wheel, + / − | Zoom |
| Space | Pause |
| 1 – 6 | Speed 1× … 32× |
| Tab | Colony panel (stats, priorities, upgrades, weather, saves) |
| H | Hide the HUD (good for recording your own reels) |
| V | Follow the selected ant |
| P / M / T | Plan, moisture and pheromone-trail views |
| R | Ant roles: coloured pips → full colour view → off |
| O | Director camera (follows the most interesting thing happening) |

**Manage**: B paints tunnels to dig · C places a chamber (nursery, granary, gallery, midden, royal) · X cancels plans.
Spend stored food on **upgrades** (packed walls, weather sense, soldiers, aphid herding, nuptial flights…).

**God**: G water · F food · N soil · K rock · E excavate · Z release an animal · L lightning. The *World* tab in
the panel lets you summon any weather or event.

## Files

- `game/`: the game itself (plain HTML + JavaScript, no build step)
- `tools/install-shortcut.ps1`: recreates the desktop shortcut
- `tools/make-icon.ps1`: regenerates the icon
- `tools/serve.ps1`: tiny local web server, used only for development/testing
