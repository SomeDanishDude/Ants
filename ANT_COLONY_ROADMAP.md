# Ant Colony — Game Design Roadmap

_Brainstorm of 105 ideas from 7 design lenses, merged into 55 candidates, each checked against the real code (and a headless Linux build of the sim), scored by 3 independent judges, then ranked. Weighting follows the owner brief: gameplay & player agency first; a layered blend of cozy + opt-in challenge + strategy._

## Vision

Following this roadmap turns Ant Colony from a beautiful ant farm that the leaks themselves decide into a layered game you play across the year. The fix pass makes winter fair, so preparation beats luck. A food runway and reserve line turn autumn into a growth-versus-stores bet. Each threat already gives a 7-9 h warning, and those windows now get answers with real costs: recall, a temporary seal, muster, moving the queen, scent trails. An alert tray and speed governor make 32x playable. Every year ends in a per-biome Hard Season exam with an honest Brief and a star Verdict. Collapse becomes a Brink with desperate orders and succession, not a 40-day zombie fade. Pacts let each player pick a layer. Cozy keeps the life but drops the instakills, adds a keeper's daily allowance and a documentary Watch Mode. Wild stacks hardships for score, with Ironman, Trials and records. Strategy players get stances, chamber roles, aphid pastures, outposts and finally a remembered rival colony with territory and war parties. Under all of it sit a command log, typed facts, a fate stream and a headless harness, so every lever can be tuned on replicates rather than guessed.

## What the evidence says (headless playtest, ~75 long runs + ~20 instrumented colonies)

- **No player strategy beat the default AI through the first winter** (36 replicate runs: default, eager buying, reserve-aware buying, scripted building, forage-heavy priorities). Today, decisions don't matter: outcomes are decided by leaks.
- **Nurses throw away 85–95% of the food they take from storage** (AntBehavior.cpp:568). Stores that should last ~10 winter days last ~2.
- **First winter is a death spiral in snow biomes**: 26 of 36 meadow runs lost ≥90% of the colony; 12 queens died. Diggers keep hauling soil outside below 0 °C and freeze (231 diggers vs 1 forager).
- **The nest stops growing around day 16–20**: dirt carriers can't reach any dump spot once the spoil mound grows, so the planner never expands — 800-ant colonies live in 8 chambers with 1 entrance.
- **Surface flora collapses to ≤20 plants by day 20** because food lying on a plant's stem counts as burial (84% of plant deaths).
- **The 'lone founding queen' start is unwinnable** (7/7 died; her food reserve is set but never read). **A mole kills the queen instantly**, ignoring her hp.
- **Pacing**: first 9–11 days have no major event; then disasters cluster (meadow days 23–27: 2 raids, 3 centipedes, a spider and a cold snap). Raid summaries call routs 'triumphs'; predators keep killing after 'leaving'.
- **Threats already come with 7–9 in-game hours of warning — but the player has nothing to do with them** (that's ~1–2 s of real time at 32×).

## Recommended first build

Build bundle 1 first, then bundle 2 straight after. (Key file paths in this roadmap are relative to /home/user/Ants/AntColony/src.) Start with the cheap plumbing: C05's bless tool, the gameplay regression tests and the committed tools/headless harness, plus C02's slider routing and command log. Those are a few days' work, and they make the retune measurable, because today any command reshuffles the weather and single-seed A/B runs are meaningless. Next comes C01, the fair-winter pass. Its bugs are confirmed to the line: the nurse leak at AntBehavior.cpp:568, the dump self-lock, cold diggers, the mole instakill, the leaving-but-biting predators, plant burial and the founding reserve. Validate it on 36 replicates. Until it lands, no player policy beats the default AI, so every lever the owner wants would be noise. Then ship C06 immediately: 'Winter in 6 d · need ~700 · have 312' and a reserve line are the first real decision, and the cozy Auto setting makes it safe for watchers. N3 (no more zombie colonies, plus 'same world, try again'), C15 legibility and N4's purchase guard ride along cheaply. The first gameplay release is bundle 2's core: N2 entrance registration, C08 Recall/Seal/Muster, and C07's alert tray and SpeedGovernor, with C44's Watch Mode slice on the same governor. That fills the 7-9 h warning windows that already exist with three verbs of different cost, and makes 32x playable. Add C12's Brief and Verdict next (it reuses C06's estimator), and the loop the owner asked for is complete: read the forecast, place an autumn bet, answer the warnings, get graded at spring. Every item in that stretch is S or M, and all but C01 leave default behaviour unchanged.

## Bundles (pick these)

### 1. Fair Winter Foundation

Make the game fair and legible. Fix the leaks that decide outcomes, then give players the first real economy lever: a visible winter target with a reserve line. It also ends zombie colonies and the upgrade trap.

- **Items:** C05, C02, C01, C06, C15, N3, N4
- **Effort:** About L-XL in total: C05 M, C02 S, C01 M, C06 M, C15 S, N3 S, N4 S-M
- **Build order:** 1) C05 parts 1, 2 and 4 (bless tool, gameplay tests, committed headless harness) together with C02, so the retune runs on replicates and every later verb logs uniformly. 2) C01, validated on 36 replicates; fold in brood recycling, the snowless-winter rule and the dry-spell cap. 3) C06 ledger and reserve right after, since its runway model is reused everywhere. 4) C15, N3 and N4 ride along; re-price N4 on the post-C01 economy. Add C05 part 3 (fate stream) before any retry or Trials work.

### 2. Answer the Warning

Every threat already gives a 7-9 h warning. This pack fills it with costly verbs (recall, temporary seal, muster, move the queen, scent and rally) and an alert tray that slows or pauses at contact, then credits your orders in an honest episode report.

- **Items:** N2, C08, C07, N1, N7, C44, C03, C27, C14
- **Effort:** About XL: N2 S-M, C08 M, C07 M, N1 S-M, N7 4×S, C44 Watch slice S, C03 S, C27 M, C14 M
- **Build order:** N2 first (Seal must cover every opening). Then C08 with ETA as text. Then C07 tray and SpeedGovernor, with C44's Watch Mode slice on the same governor (one speed system). N1 becomes an alert answer for moles and floods. N7 verbs fill the remaining moments. C03 and C27 then grade each crisis and list the orders given. C14 last, since it reuses C08's Rally mark.

### 3. The Year as a Game

Seasons become acts: an autumn Brief, a per-biome Hard Season exam and a star Verdict. A pact dial picks Cozy, Natural or Wild. The Brink turns collapse into desperate choices and succession. Stances and chamber roles make depth and timing the skill.

- **Items:** N8, N10, C12, C13, C04, C26, C34, C24, C16, C09
- **Effort:** About XL: N8 S, N10 S-M, C12 M, C13 M, C04 M, C26 M, C34 M, C24 M, C16 M, C09 L
- **Build order:** N8 season hook and N10 card stack first (both S, and shared by many cards). C12 reuses C06's estimator. C04 hygiene and slots merged with C26 phase 1 (confirmations), then C13 with its calibrate group (needs the C04 run-config block). C34 Brink with N3's Orphaned state, then C24 autopsy on its card. C16 chamber cards, then C09 stances (ship Grow/Stockpile multipliers before Hunker biology). C26 phase 2 rewinds once the fate stream exists.

### 4. Runs, Trials and Dynasties

For goal-seekers. Score, records and retire-on-a-high; curated Trials with medals; a playable founding start; the nuptial flight as the year's finale with a lineage that seeds the next world; ranks, Season Page lessons and a storyteller with omens and Great Events.

- **Items:** C23, C19, C10, C11, C36, C35, C29, C30, C18, C28
- **Effort:** XL+: C23 M, C19 XL, C10 L, C11 L, C36 L, C35 L, C29 M, C30 M, C18 M, C28 L
- **Build order:** C23 after C12/N3. C10 items 1-4 (M) early, since founding is a strong opt-in challenge. C11 half A once N4 re-prices Royal Brood and a colony name exists. C29 Field Notes after the bundle 2 verbs settle. C30 and C18 share N8 and must be reconciled (ranks gate, lessons are traits). C19 needs the fate stream and C12. C28 after C27 and C13. C36 then C35 last.

### 5. Living Nest and Meadow

Ant realism as strategy. A living meadow with aphid pastures and root herds, builder tools that show depth trade-offs, earthworks the water physics tests, food that rots by type, repletes, species signatures and social immunity.

- **Items:** C25, C33, N9, C32, N5, C21, C31, C45
- **Effort:** About XL: C25 L, C33 M, N9 M, C32 L, N5 S-M, C21 XL, C31 L, C45 M
- **Build order:** C25 PR A (with mandatory cost readout) and C33 first; both reuse C01's dump fix. N9 vigour before C32 pastures. N5 freshness with C21 phase 1 (seed preference, prices). C31 repletes after freshness makes granaries leaky. C45 last, defaulting to Mild under C13 Cozy. C21 phase 2 once plants live.

### 6. Rivals and Territory

For the strategy fan. Raids become a remembered rival from one side that grows and limps home. Guard posts and a named nemesis add defence play. Later a living neighbour mound, breathing borders, war parties and an opt-in Dominion match.

- **Items:** C20, C38, C40, N6, C37, C39, C51
- **Effort:** XL+: C20 phase 1 S/M then phase 2 L, C38 M, C40 M, N6 M, C37 L, C39 L, C51 M
- **Build order:** C20 phase 1 right after C08 (high value at S/M), with N7's brood chase. C38 guard posts and C40 nemesis next. N6 ant bins before any C20 phase 2 agents. Then C37, C39, and C51 Dominion last, since its fun is borrowed from all three.

### 7. Keeper's Corner and Documentary

The cozy layer. A banked daily care allowance, named favourite ants and obituaries, documentary Director and captions, while-you-were-away digests, the Colony Book, a nest timelapse, the Field Guide, sound and visual feel.

- **Items:** C48, C53, C22, C41, C43, C46, C54, C42, C49, C47, C52, C50
- **Effort:** XL in total, mostly M-L presentation work with no sim risk
- **Build order:** Ship the C48 and C53 bug fixes first (they belong in the fix pass). C22 after C01. The C43 colony-name part (S) early, since C11 needs it. C41 and C46 next. C54 timelapse (cheap sidecar). C42 then C49 (visitors pay off in the guide). C47 audio. C52, then C50 (needs N9). C44's Director 2.0 and captions slices follow its Watch Mode slice from bundle 2.

## Ranked candidates

| # | ID | Title | Tier | Effort | Impact | Judges |
|---|---|---|---|---|---|---|
| 1 | C06 | Winter Ledger, food runway and reserve line | headline | M | huge | 8.55 |
| 2 | C08 | Answer the warning: Recall, Seal, Muster, Rally | headline | M | huge | 8.55 |
| 3 | C12 | The Hard Season: Brief and Verdict | headline | M | huge | 8.35 |
| 4 | C01 | Fair-winter bug-fix and balance pass | foundation | M | huge | 8.3 |
| 5 | C09 | Colony Stances and overwintering | headline | L | high | 7.6 |
| 6 | C07 | Alert tray, SpeedGovernor and threat telegraphs (absorbs C17 dilemmas) | headline | M | high | 7.55 |
| 7 | C34 | The Brink: last stand, succession and comeback | headline | M | high | 7.45 |
| 8 | C13 | Pacts, Hardships and honest odds | headline | M | high | 7.35 |
| 9 | C14 | Scent marks and windfall Claim | headline | M | high | 7.35 |
| 10 | C32 | Aphid pastures and root herds | headline | L | high | 7.15 |
| 11 | N3 | Colony endings: Orphaned state, end card, same world again | foundation | S | high | — |
| 12 | N4 | Upgrade shop 2.0: exact effects, purchase guard, species prices | quick-win | S-M | high | — |
| 13 | N1 | Royal residence: choose or move the queen's chamber | quick-win | S-M | high | — |
| 14 | N7 | Small crisis verbs: forage leash, wish chips, dig them out, brood chase | quick-win | S | medium | — |
| 15 | C11 | Nuptial flight finale and cross-world Lineage | headline | L | high | 6.6 |
| 16 | C19 | Trials, Crisis Drills and the Daily Colony | headline | XL | high | 6.6 |
| 17 | N2 | Player entrances and shaft registration | foundation | S-M | medium | — |
| 18 | C10 | The Founding: a playable one-queen start | headline | L | medium | 6.45 |
| 19 | C16 | Chamber Cards and nursery roles | expansion | M | medium | 6.45 |
| 20 | C20 | Rival colony: remembered rival, then neighbour mound | expansion | XL | high | 6.45 |
| 21 | C18 | Season Page: prompts and trade-off Lessons | expansion | M | medium | 6.25 |
| 22 | C28 | Storyteller: seasonal chapters, omens and Great Events | expansion | L | medium | 6.25 |
| 23 | C27 | Episodes: crises with an honest ending | foundation | M | medium | 6.2 |
| 24 | C26 | Safe hands, dawn rewind and run modes | quick-win | M | medium | 6.1 |
| 25 | N8 | Season hook, Season Report and gentle goals | foundation | S | medium | — |
| 26 | C24 | Because of You: autopsy and trend warnings | expansion | M | medium | 6 |
| 27 | C25 | Blueprint digging, site verdicts and soil lenses | expansion | L | medium | 6 |
| 28 | C33 | Earthworks: backfill, dams and spoil berms | expansion | M | medium | 6 |
| 29 | C44 | Documentary Watch Mode, Director 2.0 and captions | quick-win | M | medium | 6 |
| 30 | C15 | Idle Hands: wanted vs working and the ready reserve | quick-win | S | medium | 5.95 |
| 31 | C22 | Keeper's Hand: a banked daily care allowance | expansion | M | medium | 5.9 |
| 32 | C36 | Heirs, orphan males and outposts | expansion | L | medium | 5.8 |
| 33 | C40 | Nemesis predators and the Hunt | expansion | M | medium | 5.8 |
| 34 | N6 | Performance headroom: ant bins and honest speed | foundation | M | medium | — |
| 35 | N10 | Card stack manager and Keeper's Book shell | foundation | S-M | medium | — |
| 36 | C30 | Colony ranks (doctrine tree deferred) | expansion | M | medium | 5.45 |
| 37 | C39 | War parties: raid the rival for brood | later | L | medium | 5.4 |
| 38 | C31 | Honeypot repletes and majors | expansion | L | medium | 5.35 |
| 39 | C21 | Species signatures | expansion | XL | medium | 5.25 |
| 40 | N5 | Food freshness by type | expansion | S-M | medium | — |
| 41 | C23 | Colony score, Records Book and Feats | expansion | M | medium | 5.1 |
| 42 | C29 | Field Notes onboarding (campaign later) | expansion | M | medium | 5.1 |
| 43 | C38 | Guard posts | expansion | M | low | 4.9 |
| 44 | C45 | Social immunity: mould, grooming and the midden | expansion | M | low | 4.9 |
| 45 | N9 | Living plants: vigour and growth | foundation | M | medium | — |
| 46 | C41 | Named ants and the notable cast | expansion | M | medium | 4.55 |
| 47 | C46 | While You Were Away: digest, skip-ahead and desk mode | expansion | M | low | 4.55 |
| 48 | C51 | Dominion match mode | later | M | low | 4.5 |
| 49 | C50 | Seed garden (terrarium later) | later | L | low | 4.35 |
| 50 | C37 | Territory borders and ritual tournaments | later | L | low | 4.25 |
| 51 | C05 | Bless tool, gameplay regression tests, fate stream and headless harness | foundation | M | high | 4.1 |
| 52 | C04 | Save hygiene, run-config block and save slots | foundation | M | medium | 3.95 |
| 53 | C55 | Leafcutter ants (prestige unlock) | later | XL | low | 3.95 |
| 54 | C42 | Field Guide | later | L | low | 3.9 |
| 55 | C35 | Sister mounds and the queen lifeline | later | L | low | 3.8 |
| 56 | C02 | All player actions through cmd:: with a command log | foundation | S | medium | 3.65 |
| 57 | C54 | Nest timelapse (instant replay deferred) | later | M | low | 3.55 |
| 58 | C43 | Colony Book: names, season notes, annals, farewell | later | L | low | 3.45 |
| 59 | C47 | Procedural ambience and information cues | later | L | low | 3.35 |
| 60 | C49 | Gentle visitors and nest guests | later | L | low | 3.35 |
| 61 | C53 | Feel pass, formicarium frames and frost on the glass | later | M | low | 3.2 |
| 62 | C03 | Typed sim facts | foundation | S | medium | 3 |
| 63 | C48 | Friendly front door, comfort options and UI bug pack | later | M | low | 2.85 |
| 64 | C52 | F12 stills, auto-polaroids and 9:16 reel frame | later | L | low | 2.65 |

_Judge mean = 0.45 × agency + 0.35 × player-joy + 0.2 × build-value (0–10). N-items were added from judge-identified gaps and have no judge score._

## Candidate details

### 1. Winter Ledger, food runway and reserve line (C06)

*Runway, an RNG-free winter forecast and a player-set reserve line make the top killer visible.*

- **Theme / tier:** Colony Command / headline · **Effort:** M · **Impact:** huge
- **Why it matters:** Winter famine is the dominant death spiral: 26 of 36 meadow runs lost 90% or more in winter 1, with no warning. This is the first real economy lever, and its upkeep and runway functions are reused by C07, C12, C24, C29 and C34.
- **Player decisions:** How much food to hold back against growth or upgrades; whether to override the reserve for a purchase; Auto (= forecast need) for cozy players.
- **Design:** Extract Colony::upkeepPerDay() (keep FP order). Add transient daily counters: upkeep, nurse draw, upgrade spend, forager-in vs cleaner-in. The card shows 'Food 312 · 9 d', where runway = food / max(1, upkeep + 1-day nurse draw); green >10, amber 3-10, red <3. The forecast walks Weather::seasonalTemp with no RNG. A lean day is noon temp < cold limit + 3 C, or winter in a snow biome. need ≈ leanDays × upkeep × 0.35 + brood × meals left × 0.67 (Lasius at 400 ants gives ~700). From summer d5 the clock card shows 'Winter in 6 d · need ~700 · have 312'; snowless biomes read 'Mild winter'. Reserve 0-2000 or Auto: Buy refuses below it (Shift overrides). Below the line the queen lays ×0.25 and nurses feed only larvae past half their stage. Drop the ration tiers (exploit). Add a 60×18 sparkline, graph axes and season bands, 'Buy · 80 (runway 9→4 d)', and '32×→21×' speed honesty.
- **Prerequisites:** C01 nurse-leak fix; C02 cmd::setReserve
- **Risks:** The runway is fiction until C01 lands. Write the reserve key only when non-default (fingerprint). The forecast must use the real upkeep code.
- **Key files:** `sim/Colony.cpp:365-371,343-355,394-405`, `sim/AntBehavior.cpp:232,584-596`, `sim/Weather.cpp:71-78`, `ui/Hud.cpp:196-290`, `ui/Panel.cpp:261-292,457+`, `io/SaveNative.cpp`

### 2. Answer the warning: Recall, Seal, Muster, Rally (C08)

*Three threat verbs with three different costs fill the 7-9 h warning windows that exist today.*

- **Theme / tier:** Colony Command / headline · **Effort:** M · **Impact:** huge
- **Why it matters:** The game already telegraphs raids (about 8.8 h ahead) and spiders (about 7 h), but the player can do nothing in that window. Seal is gated behind Weather Sense, and today it trivialises raids.
- **Player decisions:** Lose intake (Recall), or buy a short door that raiders chew through (Seal), or spend labour plus a cooldown (Muster); where to rally; how much to invest in scouts.
- **Design:** Recall: cmd::recall sets recallUntil = tick + 750 (2 h), and canForage &= !recall. Seal: remove the upgrade gate. A manual seal sets nest.manualPlug, which automation never overrides; a manual reopen clears it and zeroes plugTimer. Plugs become packed TOPSOIL + Flag::PLUG so they stop sliding down the shaft. Raiders stuck 90 ticks beside a PLUG cell chew it to AIR, so a seal buys 0.05-0.1 day instead of immunity. Warn '1 opening can't be sealed'. Muster: 3 h (1125 ticks) with a 1-day cooldown; defendN = max(defendN, 0.3 × workers), taken from Rest first; with no threat, F::THREAT is sourced at the shafts so defenders pre-post. Rally: one F::THREAT point for 2 h (escorts for C14). ETA chips: distance / (speed × 375) h. Scout share slider 2-10% (today 3.5%). Defer alarm pheromone, brood evacuation and army ants.
- **Prerequisites:** C02; N2 entrance registration; C07 (ETA can ship as text first)
- **Risks:** Seal must stay temporary or it becomes a no-brainer. Write new colony scalars only when non-zero. Raider dig-through slightly changes auto-plug raids.
- **Key files:** `sim/Colony.cpp:482,509-531,655,682`, `sim/Nest.cpp:493-526`, `sim/Creatures.cpp:281-370`, `sim/Nav.cpp:101-111`, `ui/Panel.cpp:421-426`, `sim/Commands.h`

### 3. The Hard Season: Brief and Verdict (C12)

*Each year becomes an act: an honest autumn Brief with a stockpile target, then a 1-3 star spring Verdict.*

- **Theme / tier:** Goals, Progression & Challenge / headline · **Effort:** M · **Impact:** huge
- **Why it matters:** Stores on winter day 0 already predict the outcome (370 food/255 ants ended with 294; 0/397 ended with 4), but nothing says so. This is the clearest 'more of a game' frame, and it is fingerprint-safe.
- **Player decisions:** Growth against stockpile in autumn; whether to let diggers work in the cold; nursery depth for Hard and Brutal tiers.
- **Design:** Uses N8's season hook. The exam fits each biome: winter (meadow, forest, prairie), heat (scrub: forced heatwave +3 C), autumn drought (Mediterranean, 8-12 d), wet season (tropical: seasonalWT +12 for 6 d plus a cloudburst). On autumn d0, roll the tier from Rng(seed+':exam:'+year): Mild 25 / Normal 45 / Hard 22 / Brutal 8%, a shift of +2.5 / 0 / -3 / -6 C ramped over d7-10 into temp and tempAt. BRIEF (d0, reminder d7): tier (exact with Weather Sense, otherwise two adjacent), 'foraging stops ~autumn d8, resumes ~spring d3', and a target bar = noForageDays × cold upkeep + 2 meals per larva (×1.5 until C01). DORMANCY (default on): below 2 C, dig ×0.15 and trash ×0.3, and carriers wait while T<0. VERDICT on spring d0: S = pop / pop at winter start. 1★ = queen alive and ≥10 ants; 2★ = S≥0.5; 3★ = S≥0.75 and brood ≥ pop/10. Show the top-3 causes and append to meta exam.records.
- **Prerequisites:** C01; C06 runway estimator (one function); N8 season hook
- **Risks:** Write the 'exam' block only when present. The Verdict must not feel random, so the Brief's numbers come from the real upkeep code. One-dimensional until C09 adds stances.
- **Key files:** `sim/Story.cpp:271`, `sim/Weather.cpp:86-91,170`, `sim/Colony.cpp:650-651`, `sim/AntBehavior.cpp:248-264`, `ui/Hud.cpp:196-235`, `io/SaveNative.cpp:251,421`

### 4. Fair-winter bug-fix and balance pass (C01)

*One patch fixes the measured leaks that decide outcomes today, so preparation can matter.*

- **Theme / tier:** Foundations & Fixes / foundation · **Effort:** M · **Impact:** huge
- **Why it matters:** In 36 replicates no command policy beat the default AI, because nurses destroy 85-95% of fetched food, nests self-lock at 1 entrance, diggers freeze, moles instakill queens and founding is unwinnable. Every later lever is noise until this lands.
- **Player decisions:** None directly. It makes stockpiling, depth and reserves into real bets.
- **Design:** (1) Nurse leak: AntBehavior.cpp:568 credits leftovers (foodDebt -= portions/1.5, floor -(0.5·workers+5)); at the floor the nurse carries the food back. Fetch only while hungryLarvae > portionsInFlight. (2) Surface <1 C (resume at 3 C): digN and surface trash work = 0; dirt and midden loads stay indoors. (3) Self-lock: F::DUMP at colTop(x)-1 with cone cap 4+0.12(dx-8) out to dx 140; move newEntrance above the 82% gate (Nest.cpp:383/412). (4) Leaving hunters bite only if hurt that tick. (5) The founding queen's upkeep comes from Ant::reserve. (6) Mole contact costs the queen 0.5 hp per roll instead of killing her. (7) FOOD/CORPSE/WASTE no longer bury plants; cap the dry-spell counter. (8) Heat damage uses droughtTol. (9) Honest raid tally. (10) 'flew away' is not a death; foodIn counts foragers only. (11) Fix the snowless-winter rule (Events.cpp:98). (12) Brood recycling: when foodDebt >3, recycle one brood per 30 ticks (egg 0.6, larva 1.2). Validate on 36 replicates: meadow keeps ≥40% of peak in 4 of 6 runs; founding reaches 8 workers by d15 in 5 of 6.
- **Prerequisites:** C05 bless tool and headless harness (soft)
- **Risks:** Over-fixing into a no-fail farm, so keep spiders and cold snaps lethal. Richer colonies (Mediterranean already ~800+) need an upkeep and perf retune (N6). Re-bless the fingerprint. Keep the CreatureTests strings.
- **Key files:** `sim/AntBehavior.cpp:548-603,750-756`, `sim/Colony.cpp:99-106,365-391,638-696`, `sim/Nav.cpp:141-160`, `sim/Nest.cpp:383,412`, `sim/Creatures.cpp:155-165,296-307,480`, `sim/Plants.cpp:187-192`

### 5. Colony Stances and overwintering (C09)

*A seasonal dial (Balanced, Grow, Stockpile, Hunker) where Hunker is real overwintering in a chosen chamber.*

- **Theme / tier:** Colony Command / headline · **Effort:** L · **Impact:** high
- **Why it matters:** It holds the year's two biggest calls, when to stop breeding and how deep and how early to hunker, each grounded in diapause and cluster biology.
- **Player decisions:** Stance timing; winter chamber depth (shallow is cheap but cold snaps bite, deep burns food); manual control or 'let the colony decide'.
- **Design:** Balanced multiplies by literal 1.0 and stays bit-identical. Switching lerps over 0.5 day, with a 1-day cooldown. GROW: eggs ×1.3, nurse ×1.2, queen upkeep 1.6→2.2, +1 nursery need. STOCKPILE: eggs ×0.35, nurse ×0.7, forage ×1.3, dig ×0.5, reserve set to Auto. HUNKER: F::NEST is sourced only in the winter chamber (chosen on the C16 card; default the deepest gallery). Dig is 0 below 4 C; forage only when T > limit + 4; eggs ×0.1; larvae diapause. Cluster upkeep × m(T) = clamp(0.1 + 0.045T, 0.1, 1), with T = tempAt(depth) + 1.5·min(1, n/100) (3 cm ≈ 0.1, 20 cm ≈ 0.44). Below -1 C clustered ants lose 0.05 hp/h. Wake when soil at cluster depth stays above 7 C for 0.5 day; diapaused larvae then develop ×1.5. Auto rule: Grow until summer d7, Stockpile when runway < need, Hunker at the first lean day (default under Cozy). Ship Grow and Stockpile first.
- **Prerequisites:** C01; C02; C05; C06; C16
- **Risks:** Medium confidence. If Hunker has no forage cost it becomes a yearly chore. An Auto default changes every winter. Masked entirely without C01.
- **Key files:** `sim/Colony.cpp:365-371,394-405,436-447,649-656`, `sim/Nav.cpp:95-96`, `sim/Weather.cpp:85-91`, `ui/Panel.cpp:385-403`, `sim/Commands.h`

### 6. Alert tray, SpeedGovernor and threat telegraphs (absorbs C17 dilemmas) (C07)

*Live, resolvable alerts with answer buttons and per-type notify/slow/pause make 32x playable as a game.*

- **Theme / tier:** Clear Information & UI / headline · **Effort:** M · **Impact:** high
- **Why it matters:** The median gap from 'a wolf spider is hunting' to its first kill is 37 s at 1x but 1.2 s at 32x. Slow-on-events is sticky and fires at the wrong moments.
- **Player decisions:** Which answer to pick before the deadline (the default equals today's AI); per-type interruption level.
- **Design:** New ui/Alerts polls read-only state with 0.25-day hysteresis. Eight alert types: storm (ETA timeLeft×24 h), predator (amber, then red on contact), surface frost or heat with ants outside, runway (<3 d amber, <1 d red), cold nursery (<6.5 C), flooding (>18%), queen below 50% hp, plan stalled for 1 day. The tray sits under the colony card: up to 5 rows with icon, countdown, Look and answer buttons. Settings set each type to notify, slow or pause (queen = pause; contact, nursery flood and starving = slow). One SpeedGovernor, shared with C44, restores the player's speed 5 s after the last hold clears. Banner priority queue; notices age only while running; repeats stack as ×N. Telegraphs: edge chevrons with ETA, a bird dive shadow, a waterline %. Dilemmas (ex-C17) are turning-point alerts with 2-3 cmd:: answers and a deadline, at most one per 1.5 days. Add plain-language creature intent tags.
- **Prerequisites:** C08 and C06 so alerts have answers; C02
- **Risks:** It becomes a nag if it ships without verbs or with more than 8 types. Do not raise warnLead (it is serialized and drives auto-plugging).
- **Key files:** `ui/Hud.cpp:89-131,182-192,239-288,361-402`, `app/Game.cpp:100-116`, `app/Settings.h`, `sim/Weather.h:51-53`, `sim/Creatures.cpp:295,509-526`

### 7. The Brink: last stand, succession and comeback (C34)

*When collapse looms, time slows and once-per-episode sacrifice orders appear, including raising a new queen.*

- **Theme / tier:** Goals, Progression & Challenge / headline · **Effort:** M · **Impact:** high
- **Why it matters:** Today the crash passes in about one in-game day with nothing to do, followed by a 40-100-day zombie colony. Collapses are common, so this is frequent drama.
- **Player decisions:** Sacrifice the future for the present (eat the eggs, seal and sleep, queen's fast), each once per episode; raise an heir or accept the end.
- **Design:** A condition ladder every slowUpdate, shown as a pill and a graph tint. Strained: stores <3 d or pop -20% in 2 d. Crisis: starving >0.3. Brink: pop ≤ max(10, 10% of peak), or starving >1.0, or queenless. Then Orphaned and Perished. On Brink: one banner, slow to 2×, starvation hazard capped at 0.3/day (~1 day to act). Last Stand card: Eat the eggs (killBrood 'eaten', foodDebt -0.5 each, no laying for 2 d; reuses C01's recycling helper); Seal and sleep (plug without Weather Sense, adult upkeep ×0.6 for up to 3 d, forage 0); Queen's fast (queen upkeep 1.6→0.5, starvation-exempt for 3 d, no laying). Succession: when queenless and a worker larva exists, 'Raise a new queen' makes it a Princess (5 meals) that nurses prioritise; at eclosion it becomes Caste::Queen. Otherwise the colony is Orphaned (N3 end card). Comeback (Brink → Thriving within 10 days): +200 score and the Phoenix feat.
- **Prerequisites:** C02; C07; N3
- **Risks:** Must be the single owner of egg-eating and succession, reused by C31 and C36. Add a kill-queen succession test.
- **Key files:** `sim/Colony.cpp:226-262,365-410,384-390,556-562,638`, `sim/Commands.h`, `ui/Hud.cpp colonyCard`, `io/SaveNative.cpp`

### 8. Pacts, Hardships and honest odds (C13)

*The layering dial: Cozy, Natural or Wild presets of 9 legible cards with score multipliers and honest pair ratings.*

- **Theme / tier:** Goals, Progression & Challenge / headline · **Effort:** M · **Impact:** high
- **Why it matters:** The only difficulty control today is one checkbox that also removes windfalls. Cozy players lose the life with it, and challenge players get no opt-in stakes.
- **Player decisions:** Which hardships to accept for score (several change the plan, such as Brittle Soil and No Planner); which blessings to keep; which biome-species pair to play.
- **Design:** Pacts are presets of cards, shown as clock-card chips. Hardships: Hungry Neighbours +25% (raid minPop 120→70, rate ×2); Spider Country +15% (rate ×2, hp 55→75); Long Winters +30% (exam tier one harsher); Brittle Soil +15% (collapse ×2 at Physics.cpp:226); No Planner +20%; Old Queen +20% (locked until succession exists). Blessings: Gentle Predators -15% (no bites while leaving); Sturdy Queen -10% (a mole deals 2 hp); Kind Famine -20% (hazard capped at 0.15/day, queen exempt). Multiplier = 1 + sum, clamped to [0.4, 2.5]. Cozy = 3 blessings + windfalls ×1.25. Wild = Hungry Neighbours + Long Winters + Spider Country. Lowering is allowed any time; raising only at a year boundary. Split the events toggle into Predators / Disasters / Windfalls under the master switch. Odds table for the 6 natural pairs plus founding (1-5 pips and a danger line), re-blessed by a headless calibrate group after C01. The first world defaults to a Gentle pair.
- **Prerequisites:** C01; C04 run-config block; C12 for Long Winters
- **Risks:** Pure rate multipliers would be invisible padding, so keep the deck small. Calibrate after C01. Write the 'mods' key only when non-empty.
- **Key files:** `sim/Events.cpp:83-104`, `sim/Physics.cpp:226`, `sim/Creatures.cpp:295-307,480`, `sim/Colony.cpp:384-390`, `ui/Menu.cpp`, `io/SaveNative.cpp`

### 9. Scent marks and windfall Claim (C14)

*Capped, fading Trail and Repel marks plus one-click Claim on windfalls, with spiders that ambush strong trails.*

- **Theme / tier:** Colony Command / headline · **Effort:** M · **Impact:** high
- **Why it matters:** Frequent, visible, non-god agency in the ants' own language. Windfalls arrive about once a day (20-108 food each) and rot in about 1.5 days.
- **Player decisions:** Where to spend 1-6 marks; food against exposure on long or busy trails; whether to escort a claim.
- **Design:** A Scent tool (G) with Trail, Repel and Rally (Rally comes from C08). Capacity 1 + floor(pop/100), max 6. TRAIL pushes FoodSpot{s=3, player, hold 0.5 day}: full strength for 4500 ticks, then the existing 4 h half-life, reinforced by real pickups. While any player spot exists, departing non-scout foragers adopt a spot with p = 0.5 + 0.1·s_max (≤0.8), weighted by s; otherwise the old uniform path runs with the same RNG draws. REPEL: 14-cell radius, not within 12 cells of an entrance. scanFood ignores food inside it, followTrail reads 0, and explorers reverse at its edge. CLAIM: dead-insect and fruitfall notices gain 'Claim' (places a Trail mark) and 'Claim + escort' (adds Rally). Counter: on Natural and Wild, a patrolling spider has a 40% chance to target the strongest foodSpot within 300 columns. The 0.22-day trip cap makes far marks naturally weaker.
- **Prerequisites:** C01; C02; C08 Rally mark
- **Risks:** Touches the hot forager-adoption path. Without the spider-ambush rule and the cap, Claim becomes always-click.
- **Key files:** `sim/Colony.h:30`, `sim/Colony.cpp:485,630-635`, `sim/AntBehavior.cpp:369-427,468-470,526-532`, `sim/Creatures.cpp:363-367`, `app/Game.cpp:352-366`, `ui/Hud.cpp:361-403`

### 10. Aphid pastures and root herds (C32)

*Claim plants as pastures, tend growing herds, chase ladybirds, and dig toward oak roots for winter honey.*

- **Theme / tier:** Living Biology & Species / headline · **Effort:** L · **Impact:** high
- **Why it matters:** It hits all three player types and gives a nest-layout answer to the central winter famine. Today Aphid Herding is a passive timer that yields almost nothing, because plants are dead by d20.
- **Player decisions:** Near-and-safe versus rich-and-exposed pastures; how many to claim; defending herds; deep chambers by tree roots.
- **Design:** Aphid Herding costs 90 food / 40 ants (Lasius 60/30) and auto-claims the 2 nearest bushes or trees. The Pasture tool claims more: up to 1 + pop/60 within forage range. Herd caps: tree 40, bush 20, tall grass 8; a new claim starts at 5. Logistic growth r = 0.30/day when tended, -0.15 untended, none in winter. Tended for 3+ autumn days, a herd banks half its cap for spring. Task::Tend takes ceil(aphids/10) of the oldest workers. Yield 0.1 × aphids/day (Lasius ×1.5, harvesters ×0.4), dropped as HONEY every 2 units and carried home along a visible trail. 1 tree + 5 bushes ≈ 14/day, about 35% of a 150-ant colony's upkeep. Sap cost: plant food × (1 - aphids/(cap×1.6)). Ladybird creature: hp 3, no bite, 0.4/day per 5 herds in summer, eats 4 aphids/h, leaves after 2+ tenders stay within 3 cells for 60 ticks. Lasius root herds: a chamber touching 6+ ROOT cells near a live tree, cap 30, 40% yield, all year while tempAt > 0 C (~34+ cells deep in meadow).
- **Prerequisites:** C01 plant-burial fix; N9 plant vigour; C02; C05
- **Risks:** Dead content until plants survive. Adds a new Task, creature and tool.
- **Key files:** `sim/Plants.h:20-31`, `sim/Plants.cpp:193-199`, `sim/Colony.cpp:26-38,488-505,675-683`, `sim/Creatures.cpp:21-28,167-183`, `sim/Ant.h:17`, `render/EntityDraw.cpp`

### 11. Colony endings: Orphaned state, end card, same world again (N3)

*End the queenless zombie phase with an Orphaned flag, a proper end card and a one-click retry.*

- **Theme / tier:** Foundations & Fixes / foundation · **Effort:** S · **Impact:** high
- **Why it matters:** All three judges flagged it. colony.dead needs pop==0 and empty brood, so colonies drift 40-100 decision-free days and keep autosaving over the last living save. Challenge players have no retry loop.
- **Player decisions:** Keep watching, fast-forward, retry the same world, or start a new colony.
- **Design:** Set Colony::orphaned when the queen is dead and no princess, heir larva (C34) or queen brood exists. On orphaned or dead: one banner and an end card (days lived, peak, years, flights, top 3 causes from stats.causes, the 5 best chronicle lines) with Keep watching / Fast-forward to the end / Same world, try again / New colony. 'Same world, try again' calls Game::generateWorld with identical SimOptions (seed, biome, species, start, season), plus 'same fate' once C05's stream exists. Stop scoring (C23 ×0.25). Archive the slot once and stop autosaving over the living save (shared with C26 phase 1). C43's farewell page and C51's defeat reuse this flag.
- **Prerequisites:** C26 phase 1 archive (shared SaveWorker change)
- **Risks:** Must agree with C34's succession check, or an heir in progress could trigger the end card.
- **Key files:** `sim/Colony.cpp:256-262,538`, `app/Game.cpp:255,328-332`, `app/SaveWorker.cpp:26-58`, `ui/Hud.cpp`

### 12. Upgrade shop 2.0: exact effects, purchase guard, species prices (N4)

*Turn the 11-upgrade food trap into the main honest economic decision, with species-specific openings.*

- **Theme / tier:** Colony Command / quick-win · **Effort:** S-M · **Impact:** high
- **Why it matters:** Upgrades eat the larvae's food: eager buying killed a colony by d48, and Royal Brood (220 food, 250 ants) was never reached, so no run ever flew. The default AI never buys, so hands-off players never see soldiers, aphids or flights.
- **Player decisions:** Which upgrade, when, and at what runway cost; species build orders.
- **Design:** (1) Exact-effect cards ('Packed Walls: new walls collapse ×0.35'). (2) Purchase guard using C06: 'Buy · 80 (runway 9→4 d)'. Disabled buttons are truly disabled and read 'Needs 40 more · ~2 d at current intake' (fixes Panel.cpp:490-492). (3) Re-price on replicates after C01; Royal Brood goes to about 150 food / 150 ants so flights happen. (4) Per-species price table (S, no golden impact): Lasius Aphid Herding ×0.6, Pogonomyrmex Deep Excavation ×0.5, Messor Dry Granary ×0.5, Formica Strong Trails ×0.5, Camponotus starts with Soldier Caste. (5) An optional 'let the colony decide' advisor buys the next upgrade only when stores exceed reserve + 2× its cost; on by default under Cozy. Fix the Flood Instinct and Dry Granary descriptions to match the code.
- **Prerequisites:** C06 reserve and runway; C01 before pricing
- **Risks:** Re-pricing needs replicates. The advisor must never buy below the reserve.
- **Key files:** `sim/Colony.cpp:26-38,340-355`, `ui/Panel.cpp:457-497`, `sim/Data.cpp:90-147`

### 13. Royal residence: choose or move the queen's chamber (N1)

*cmd::setRoyalChamber gives counterplay to mole instakills and spring floods, and a seasonal laying-temperature lever.*

- **Theme / tier:** Colony Command / quick-win · **Effort:** S-M · **Impact:** high
- **Why it matters:** All three judges flagged it. Nest::queenChamberId is saved but never read. Moving the queen is the only answer to a fixed-depth mole bore or a rising water table, and laying already uses her depth.
- **Player decisions:** Shallow in spring for warm laying, deep for winter; move now or risk the mole; laying pauses while she travels.
- **Design:** cmd::setRoyalChamber(id), from the C16 chamber card or as an alert answer to a mole or flood. queenChamberId becomes authoritative: queenTask and allocate stop hard-coding ofType(Queen)[0]. While she is away, F::QUEEN is sourced at the target chamber so she walks there with nurses following. This also fixes the F::NEST homing bug that strands her in nurseries (AntBehavior.cpp:666-669). The target must be a Queen-type chamber (retype via C16). Laying pauses during the move (~1-3 in-game h). Laying temperature already depends on her depth (Colony.cpp:397), so the move is a real seasonal lever.
- **Prerequisites:** C02; C16 card (helpful)
- **Risks:** Moves of several hundred cells expose her to intruders. Save stays compatible (the field already exists).
- **Key files:** `sim/Nest.h:99`, `sim/Nest.cpp:125`, `sim/AntBehavior.cpp:663-669`, `sim/Colony.cpp:397,691`, `sim/Nav.cpp:67-74`, `sim/Commands.h`

### 14. Small crisis verbs: forage leash, wish chips, dig them out, brood chase (N7)

*Four S-sized decision moments that currently sit only in missing-idea lists.*

- **Theme / tier:** Colony Command / quick-win · **Effort:** S · **Impact:** medium
- **Why it matters:** Cheap, frequent trade-offs. They replace the spammable free 'Expand now' and give cave-ins and escaping raiders a response.
- **Player decisions:** Reach against exposure; what the planner builds next; pull diggers to rescue; chase a brood thief or let it go.
- **Design:** FORAGE LEASH (Stay close / Normal / Roam far): explore range 60 + min(260, 0.35·pop) ×0.5/1/1.6, and the 0.22-day trip cap ×0.8/1/1.3. Close keeps foragers inside the spiders' ±60 entrance patrol; far covers lean seasons but meets birds and cold snaps. PLANNER WISH CHIPS: 'Next: nursery / granary / gallery / deeper / entrance' adds +10 to that need in Nest::autoExpand, replacing Expand now (which forces pct = 1). DIG THEM OUT on a cave-in notice: fallen LOOSE within 6 cells becomes PLAN with dig priority ×3 for 2 h. Buried ants die after 700 ticks; one run lost 124 brood. BROOD CHASE: once raiders leave toward their side (C20 phase 1), an alert reads 'A raider is escaping with brood: 180 cells'. Chase sends 15 defenders on F::EDGE for 3 h; dropped brood is carried home and counted as recovered.
- **Prerequisites:** C02; C20 phase 1 for brood chase; C07 tray for the alerts
- **Risks:** Leash defaults must equal today. Chase is new behaviour and needs a save key.
- **Key files:** `sim/AntBehavior.cpp:476,526`, `sim/Nest.cpp:387-396`, `sim/Commands.cpp:29-35`, `sim/Story.cpp:246-264`, `sim/Creatures.cpp:118-120,318-329`

### 15. Nuptial flight finale and cross-world Lineage (C11)

*Hold or launch the flight, watch birds take princesses, get a fate card, and seed the next world with a daughter.*

- **Theme / tier:** Queens, Flights & Legacy / headline · **Effort:** L · **Impact:** high
- **Why it matters:** The capstone currently ends as a death count, and no run has ever flown. A year-end win beat for watchers, and a timing call for strategists.
- **Player decisions:** Launch now, or hold and pay upkeep while the males' lifespan runs; wait for a post-rain afternoon; alate and princess share; which daughter to continue with.
- **Design:** Half A (M): checkFlight keeps today's gates and adds sync = 1 after recent rain (otherwise 0.4). Policy: Auto (today), Hold, or cmd::launchFlight while a window is open. Holding costs 0.4 food per alate per day, and males die at lifespan ×0.4. Launch spawns 2 + alates/15 birds (≤5), and the Director frames the sky. Each princess rolls mated = min(0.95, 0.3 + 0.4·sync + 0.25·min(1, males/princesses)), then established = mated·0.25·(1 - 0.6·wind): about 2 daughters on a good day. Report: '14 flew · 5 taken by birds · 9 mated · 2 dug in'. Add alate and princess share sliders, a flight outlook under Weather Sense, and species flight calendars. Half B (M): appData/lineage.json; 'Start as daughter of X' brings one small heirloom (+10 reserve, +6 workers, or one ≤80-food upgrade).
- **Prerequisites:** C01; N4 Royal Brood re-price; Colony name (C43 part 1, S); C10 for founding daughters
- **Risks:** A reward almost nobody sees until the economy is fixed. Keep heirlooms small.
- **Key files:** `sim/Colony.cpp:547-552,699-723`, `sim/AntBehavior.cpp:686-698`, `sim/Creatures.cpp:88-107`, `app/Director.cpp`, `ui/Menu.cpp`

### 16. Trials, Crisis Drills and the Daily Colony (C19)

*Curated, retryable scenarios with medals, each built around one sharp trade-off, all on a fate stream.*

- **Theme / tier:** Goals, Progression & Challenge / headline · **Effort:** XL · **Impact:** high
- **Why it matters:** The densest decision content for challenge players, and the TrialDef engine doubles as a scripted regression harness.
- **Player decisions:** Each trial isolates one lever (stockpile, depth, siege defence); retry with a new hypothesis.
- **Design:** Phase 1 (L): TrialDef {seed, biome, species, start, season, worker and food overrides, event multipliers, a scripted [{tick, Ev}] list, examTier, goals (popAtLeast, surviveUntil, queenAlive, storesAtLeast, noDeaths(cause), raidStolenAtMost, chamberDeeperThan, flightsAtLeast), fail rules, medals, banned upgrades}. Trials always run with fate on. Launch four: 500 Before the Frost; The Long Night (forest Formica, autumn d5, 120 ants / 60 food, forced Hard); Flood Season (tropical); The Siege (forest, 160 ants, raids on d2/5/8/11). A trial card sits under the colony card; the end screen shows the medal, C24's top causes, and Retry same fate / Next. Phase 2 (M): Crisis Drills built in code, with no .antsave fixtures. Phase 3 (M): a Daily from cyrb128('daily:'+date+version) with one hardship card, a ghost line and a checksummed share string.
- **Prerequisites:** C05 fate stream; C12; C23; C01 calibration
- **Risks:** Without fate it is a dice game dressed as a puzzle. The Daily is weak offline, so ship it last.
- **Key files:** `sim/Trials.h (new)`, `sim/Sim.h:32-42`, `sim/Weather.cpp:133-135`, `sim/Events.cpp:104`, `sim/Colony.cpp:94-137`, `ui/Menu.cpp`

### 17. Player entrances and shaft registration (N2)

*cmd::placeEntrance, and auto-registration of painted shafts, make entrance count a throughput-versus-defence choice.*

- **Theme / tier:** Colony Command / foundation · **Effort:** S-M · **Impact:** medium
- **Why it matters:** Colonies sit at 1 entrance even at 800 ants, and player-dug shafts are never Entrances (no dump spots, no Seal coverage). C08, C36 and C38 all assume it.
- **Player decisions:** More doors (shorter trips, spread spoil) against more openings for spiders, centipedes and raids.
- **Design:** cmd::placeEntrance(x) uses Nest::addEntrance/commitPath (Nest.cpp:147, 336-358). Any player-painted shaft that breaks the surface is auto-registered. Registered entrances get their own dump ring, Seal coverage and nearestEntrance routing. Cost: 10 food plus shaft labour. Keep the 4/6 cap (outposts are excluded, C36). More entrances widen the threat checks (Creatures.cpp:190-191, 295), which is intended. Pairs with C01's decoupled newEntrance gate (new entrance when pop > 130 × entrances).
- **Prerequisites:** C01 entrance-gate fix; C02
- **Risks:** Changes raid and spider exposure. Watch the dump-ring count.
- **Key files:** `sim/Nest.cpp:110,147,336-369,411`, `sim/Nav.cpp:141-160`, `sim/Commands.h`, `app/Game.cpp:352-366`

### 18. The Founding: a playable one-queen start (C10)

*A sealed royal chamber, a per-species reserve, nanitics and a clutch-size gamble turn a 7-of-7 death into a real challenge mode.*

- **Theme / tier:** Queens, Flights & Legacy / headline · **Effort:** L · **Impact:** medium
- **Why it matters:** The real ant-keeper fantasy, and impossible today: the queen never reaches a chamber, and the reserve is never read.
- **Player decisions:** First-clutch size against the reserve; stay sealed or open; semi-claustral forage trips under spider risk; site pick.
- **Design:** Branch only inside spawnInitial('founding') so goldens stay exact. (1) Pre-dig the shaft and royal chamber, put the queen inside and plug the entrances; the first eclosion unplugs unless 'Stay sealed'. (2) Species reserve: Lasius/Messor 30, Camponotus 36, Formica 26, Pogonomyrmex 18, Solenopsis 22. While there are no workers: queen 0.25/day, egg 0.5, larval meal 1.0, paid from stores, then reserve. (3) Nanitics: 1 meal, hp ×0.7, life ×0.5, 0.8-scale sprites. (4) First-clutch slider 6-20: 12 eggs cost ~19.75 of 30, while 20 run dry. Ship 1-4 first (M). Then: Pogonomyrmex queen forage trips (≤0.15 day; bird dive takes 50% hp; recallable); Solenopsis pleometrosis (pooled reserve, eggs ×(1 + 0.6·extras), extras executed after the first eclosion); site pick from a preview Sim (soil column, dig ticks, stability, flood margin).
- **Prerequisites:** C05 (rewrite founding_queen_digs_alone, re-bless)
- **Risks:** Decisions are packed into the first ~15 days. The site pick is a one-off.
- **Key files:** `sim/Colony.cpp:99-107,365-371,394-447,557-563`, `sim/Nest.cpp:85-124`, `sim/Data.cpp:90-147`, `ui/Menu.cpp`, `tests/cpp/ColonyTests.cpp:138-164`

### 19. Chamber Cards and nursery roles (C16)

*Click a chamber to see depth, brood temperature, growth, flood margin and rot, and order its role.*

- **Theme / tier:** Colony Command / expansion · **Effort:** M · **Impact:** medium
- **Why it matters:** It exposes the richest hidden system (depth drives temperature, flooding and rot), and it is the UI host for C09 winter quarters and N1's royal choice.
- **Player decisions:** Summer and winter nursery placement (intruders follow the active nursery); retype; wall off.
- **Design:** Inspect-clicking a chamber shows type, % dug, depth in cm, effective brood temperature and growth (e.g. ×0.39) from the sim's own devRate(depth), brood by stage, food n/cap, flood margin ('floods if the table rises 6 more cells; spring adds up to 18'), wet walls (>215) and % packed. Orders: RETYPE (not the last royal chamber). PREFERRED NURSERY: F::BROOD is sourced only there, and brood elsewhere becomes misplaced and is carried over. WINTER NURSERY: active while the noon seasonalTemp is below 8 C, with 0.5-day hysteresis, so nurses visibly haul brood down in autumn and up in spring. WALL OFF calls C33 Fill. Raiders and centipedes path via F::BROOD, so they redirect to the active nursery (documented). An optional Natural/Wild rule halves the free surface lerp so depth matters about 1.5-2×. Exclude the brood-ladder physics (a nerf).
- **Prerequisites:** C02; C33 for Wall off
- **Risks:** Orders are modest on their own. The roles key is saved only when set.
- **Key files:** `app/Game.cpp:224-228`, `ui/Hud.cpp:592-616`, `sim/Colony.cpp:84-90,434-436,467`, `sim/Nav.cpp:63-66`, `sim/Nest.h:28-36`

### 20. Rival colony: remembered rival, then neighbour mound (C20)

*Anonymous raids become one remembered rival with a side, a strength trend and an honest tally; later a living neighbour nest.*

- **Theme / tier:** Rivals & Territory / expansion · **Effort:** XL · **Impact:** high
- **Why it matters:** Phase 1 (S/M, about 8/10 on its own per the engineer) gives raids direction and memory, and makes scouting, soldier share and C08 matter.
- **Player decisions:** Scout investment, soldier share, when to seal or muster; later, coexist or fight.
- **Design:** PHASE 1: on the first raid roll, create Rival{side, species, S=10} from Rng(seed).fork('rival'). Raids are queued 0.2 day ahead. Size = clamp(round(0.6·S + pop/80), 6, 60). Rate × (0.5 + min(1.5, food/(2·pop))), and 0 for 3 days after a raid. S grows +0.5/day in spring and summer, +0.2 in autumn. S ×0.6 when ≥70% of the raiders die, ×1.15 when ≥3 brood escape. Raiders spawn 6-9 cells inside the edge (fixes the fizzle) and leave toward their side. A massing banner with ETA fires only if a scout is within 150 columns. Colony tab: 'Fire Ants, west, strength ~24, last raid d31 repelled'. PHASE 2 (L): a lazy neighbour mound (off / peaceful / territorial / warlike), an abstract economy on the Colony formulas, and visible RivalAnt foragers capped at min(24, 0.08·pop) that make no bite calls while peaceful.
- **Prerequisites:** C01; C05; C08; N6 for phase 2
- **Risks:** Phase 2 is passive until C37 or C39 exist. Write the rival key only when a rival exists.
- **Key files:** `sim/Events.cpp:219-235`, `sim/Creatures.cpp:155-165,318-329`, `sim/Rival.h (new)`, `render/EntityDraw.cpp:173`, `ui/Panel.cpp:163-187`

### 21. Season Page: prompts and trade-off Lessons (C18)

*Three optional prompts per season; challenge prompts pay a two-card trade-off lesson that makes colonies diverge.*

- **Theme / tier:** Goals, Progression & Challenge / expansion · **Effort:** M · **Impact:** medium
- **Why it matters:** It gives each 25-minute season a short target for all three player types, and progression that does not compete with food stores.
- **Player decisions:** Which lesson to take (Huddle vs Spring Fever, Sentries vs Duck & Cover...); whether to chase the prompt.
- **Design:** At each season change (N8), draw 3 prompts from a 24-prompt pool filtered by season, snow, pop band and upgrades, using Rng(seed+':season:'+year+season). OBSERVATION pays a stamp only (worms after rain, a mast, a flight). BUILD: a nursery deeper than 150 cells, a granary holding 150+, a second entrance. CHALLENGE: ≤5 froze this winter; a raid with <10% losses; stores ≥ the Brief target on autumn d9; 40 workers born this spring. Each is tuned to finish in about 6 of the season's 10 days. A Challenge pays a LESSON (max 4 a year, auto-picked after 30 s): Huddle (cold upkeep ×0.85) vs Spring Fever (eggs ×1.25 on spring d0-4); Sentries (threat radius 100) vs Duck & Cover; Thrifty vs Hungry Growth; Cold-Hardy (-2 C cutoff) vs Heat-Hardy (+3 C); Deep Cradle vs Shallow Sun; plus 3 more. Effects stay within ±15-25% and never duplicate an upgrade. A cozy toggle hides the page.
- **Prerequisites:** N8 season hook; C12; N10 card stack
- **Risks:** Busywork. Reconcile with C30 (ranks gate, lessons are traits; no point tree).
- **Key files:** `sim/Season.h (new)`, `sim/Story.cpp:271`, `sim/Colony.cpp:365-410,480`, `ui/Hud.cpp`, `io/SaveNative.cpp`

### 22. Storyteller: seasonal chapters, omens and Great Events (C28)

*A tension budget replaces independent hourly dice, so seasons have arcs and big threats are foreshadowed.*

- **Theme / tier:** Goals, Progression & Challenge / expansion · **Effort:** L · **Impact:** medium
- **Why it matters:** It fixes the empty first ~10 days and the clustered wipeouts (forest went 140 to 49 in days 19-25). Omens turn surprises into preparation.
- **Player decisions:** Prepare on omens; kill the raider scout to delay the raid by a day; Great Event prep checklists.
- **Design:** Inside Events; windfalls stay on hourly dice. Tension T gains 8/day of calm, plus 4/day while stores exceed 3 days of upkeep. Rate ×0.4 Cozy, ×1 Natural, ×1.5 Saga. A set-piece fires when T reaches its cost (windstorm 20, spider 25, cold snap 30, cloudburst 35, centipede 40, drought 45, mole 50, raid 60), weighted by existing season rates and gates. Each season has an inciting incident by day 2-3, the costliest affordable climax on days 6-9, and quiet on days 9-10. A guaranteed quiet window follows an episode (4 / 2.5 / 1.5 days). Never two set-pieces within 1.5 days; at most 3 per season. OMENS 0.5-1.5 days ahead, named with an ETA under Weather Sense. Raid size = clamp(0.14·pop, 10, 60). GREAT EVENTS (Saga, year 2+, announced spring d0): War-band, Hundred-Year Flood, Great Drought. Keep T hidden.
- **Prerequisites:** C05; C27; C13
- **Risks:** Deliberately changes the default game (re-bless, CreatureTests counts). Must not feel scripted.
- **Key files:** `sim/Events.cpp:91-124,223`, `io/SaveNative.cpp:297-300`, `sim/Creatures.cpp:155,297-305`

### 23. Episodes: crises with an honest ending (C27)

*Named crises with a live loss counter, a grade and the orders you gave, which also ends the raid misreports.*

- **Theme / tier:** Story, Camera & Atmosphere / foundation · **Effort:** M · **Impact:** medium
- **Why it matters:** The keystone that turns hidden physics into readable cause and effect. It is reused by Brink, Nemesis, Watch Mode, the Director, the album and audio.
- **Player decisions:** None directly. It is the visible-consequence half of agency.
- **Design:** StoryKeeper-side, with no RNG. Episode {kind (Predator / Raid / Mole / Storm / Cold / Heat / Drought / Famine), title such as 'The Deluge of Day 24', open and contact ticks, start pop / brood / food, lost by cause, brood lost and stolen, killed, subject id, orders from C02}. Episodes open at spawn, warning and event calls. The first absorbed loss marks Contact and posts Kind::Episode{Contact}. death() routes matching causes into the open episode instead of the 0.75 h groups; progress lines appear at most every 2 h and only after 5+ new losses. Close when the subject dies or exits, a storm has been calm 0.25 day, or a famine has been fed 0.5 day. Grade by lost/startPop: <3% REPELLED, 3-15% HELD, 15-40% BATTERED, >40% DEVASTATED. Raids weigh killed + 2×recovered against lost + 3×stolen. Quiet episodes close with one Info line. The close banner lists losses and up to 3 orders with clock times. Save the open episodes plus the last 40.
- **Prerequisites:** C02; C03 (helpful)
- **Risks:** Update CreatureTests text and re-pin the fingerprint. The orders line stays empty until verbs exist.
- **Key files:** `sim/Story.h:35-58`, `sim/Story.cpp:126,236`, `sim/Creatures.cpp:113,155-165,322-327,492`, `sim/Colony.cpp:226`, `sim/SimEvents.h`

### 24. Safe hands, dawn rewind and run modes (C26)

*Confirm before replacing a colony, keep dawn snapshots, and choose Sandbox, Relaxed or Ironman stakes.*

- **Theme / tier:** Goals, Progression & Challenge / quick-win · **Effort:** M · **Impact:** medium
- **Why it matters:** A single misclick currently deletes a colony within about 4 minutes. Rewind lets cozy players save a beloved colony without switching danger off.
- **Player decisions:** Mode at world creation; whether to spend a rewind.
- **Design:** PHASE 1 (S, ship first): a confirm modal before Generate, Import or New world over a live colony ('Replace this colony (day 34, 412 ants)? It will be kept as a backup.' with Replace / Export first / Cancel). Copy to backups/ (keep 5). Archive a dead colony once. Write the new file before rotating .prev; Continue falls back to .prev. PHASE 2 (M): a dawn ring (last 5 dawns plus 4 season starts, ~1 MB each) with summaries; a rewind card on queen death, perish, or a 40% crash in a day. MODES: Sandbox (no score, free rewinds), Relaxed (score ×0.8, -5% per rewind, 3 a year), Ironman (×1.0, no rewinds, fate on, records eligible). Tell Relaxed players a rewind rerolls the weather until fate exists.
- **Prerequisites:** C04 slots; C05 fate stream; C23 score
- **Risks:** Rewind cheapens the exam; the mode factors handle it. Dawn snapshot hitch at 32× (add bench.snapshot).
- **Key files:** `ui/Ui.cpp (modal)`, `ui/Menu.cpp:143-162`, `ui/Panel.cpp:539-550`, `app/Game.cpp:255-332`, `app/SaveWorker.cpp:32,49-58`, `sim/Sim.cpp`

### 25. Season hook, Season Report and gentle goals (N8)

*One sim-side season/year event plus a recap card, a next-milestone bar and a 'How are they doing?' care card.*

- **Theme / tier:** Goals, Progression & Challenge / foundation · **Effort:** S · **Impact:** medium
- **Why it matters:** C12, C18, C23, C29, C30 and C43 all assume a season hook that does not exist; the banner is app-only. Cozy watchers have no gentle always-visible goal.
- **Player decisions:** Light ones: the care card points each need at the verb that helps.
- **Design:** StoryKeeper keeps lastSeason and posts SeasonBegan{season, year}, plus a Season Report card built from DayRecord and stats.causes deltas: born, died (top 3 causes), food foraged (not re-tidied), depth gained, best moment. Next-milestone bar under the nest bar: 'Next: 250 ants (182)', from MILESTONES_POP. Care card from existing state: food days left (C06), hungry larvae, brood room (the egg rate drops at brood > pop×1.1 + 18), the forage gate with its reason, nest stalled, flood risk. Each line links to its lever (inside drop, dig plan, priorities).
- **Prerequisites:** N10 card stack (soft)
- **Risks:** Write lastSeason only when non-default, or re-bless.
- **Key files:** `sim/Story.cpp:121,271`, `ui/Hud.cpp:166-168,196-235`, `sim/Colony.h:36`

### 26. Because of You: autopsy and trend warnings (C24)

*An honest ledger names the real causes of a crash and the lever that would have prevented it.*

- **Theme / tier:** Goals, Progression & Challenge / expansion · **Effort:** M · **Impact:** medium
- **Why it matters:** Today active play does worse than idle with no explanation. Dawn trend warnings move decisions earlier.
- **Player decisions:** Act earlier on the trend warnings; learn which lever to pull next run.
- **Design:** ColonyLedger, a 40-day ring per day: foodForaged, foodRetidied, upkeepEaten, mealsFed, nurseDiscard, upgradeSpent, rotted (per-row tallies in moisturePass), moleBored, and deaths by cause × role × place. Triggers: pop -40% in 5 days, queen death, death or orphaning, an exam at 1★ or less, and a dawn trend check. Ten evidence rules, ranked by attributable ants lost: Winter shortfall ('stores were 40% of target: stockpile ~N by autumn d8'), Frost workers, Spending spree (upgrades >2× the 10-day stores), Overshoot (brood >1.1× workers entering the exam), Predator tail, Flooded nursery, Mole queen, Heat foragers, Stuck nest, Nurse waste (retire after C01). Top 3 shown in the Run Report, Brink card and Story tab. At most 1 positive callback a day, from real multipliers. No invented counterfactuals.
- **Prerequisites:** C01; C02; C03; C34/C23 display surfaces
- **Risks:** Must stay terse and honest. The rot counter needs a thread-safe row tally.
- **Key files:** `sim/Colony.cpp:226-244,331-341,372-376,725`, `sim/AntBehavior.cpp:233,566-568`, `sim/Physics.cpp:352`

### 27. Blueprint digging, site verdicts and soil lenses (C25)

*Continuous strokes, undo, named failure reasons, a depth verdict and a mandatory dig-cost readout.*

- **Theme / tier:** Clear Information & UI / expansion · **Effort:** L · **Impact:** medium
- **Why it matters:** It upgrades the main existing verb. In the playtest, hand-painting stunted colonies, so the cost readout guards against the over-building trap.
- **Player decisions:** Site depth against flooding and cave-ins; how much to build against labour.
- **Design:** PR A (M): interpolate strokes at 0.5 × radius; Shift draws snapped 0/45/90° lines with a cm readout; Ctrl+Z over 20 strokes (clear PLAN on still-solid cells, pop tunnelPts, removeChamber for chambers). A side-effect-free Nest::checkChamber returns {MapEdge, WaterTable, TooShallow, Blocked, Overlap, AboveGround, TooClose} in tryChamber's exact order, so goldens stay safe. Green or red dome with the reason; water-table and spring-peak lines; a site verdict (depth, brood temperature now and at midwinter, growth multiplier, 'floods in spring'); a red checker on unreachable plans; cost = cells / observed 24 h dig rate. Fix the dead Hud.cpp:648 branch. PR B (M): Warmth, Water and Stability lenses on a separate unlit overlay texture. PR C (S): chamber tints, icons, 3-px gauges, a plaster rim on REINF walls.
- **Prerequisites:** C01 dump fix (soft); C16 shared growth helper
- **Risks:** Lenses may be look-once toys. The alpha-tag shader trap means lenses must use a separate texture.
- **Key files:** `app/Game.cpp:352-367,532-558,632-635`, `sim/Nest.cpp:240-256,470-489`, `render/WorldView.cpp:60-87`, `sim/Physics.cpp:319-325`, `ui/Hud.cpp:619-650`

### 28. Earthworks: backfill, dams and spoil berms (C33)

*Paint Fill and Spoil zones and let the real water and grain physics decide whether your dam holds.*

- **Theme / tier:** Colony Command / expansion · **Effort:** M · **Impact:** medium
- **Why it matters:** A builder's toy with real stakes in floods and mole bores. It is reused by C16 Wall off, C08 Seal and the manual dump-stall fix.
- **Player decisions:** Seal a flooding tunnel or a mole bore; raise a berm before a forecast deluge; fill labour against expansion.
- **Design:** FILL brush (underground AIR): sets Flag::FILL (free bit 32, no format change) and clears PLAN so diggers don't re-dig. While fill jobs exist, F::DUMP is sourced at the lowest supported FILL cell in each column, so every dirt carrier backfills; brood and royal cells are skipped. If no digging supplies soil, up to 8 idle ants (slider) take Task::Fill and fetch surface LOOSE within 6 cells: about one 200-400-tick trip per cell, so 8 ants plug a 3×10 tunnel in ~1 h. Fresh fill slumps when dry, creeps as mud above 228 and hardens over days, so dams built damp hold best. SPOIL ZONE brush (surface): replaces the F::DUMP spots, raises berms and fixes the dump stall by hand. Workers come from the Rest pool (C15).
- **Prerequisites:** C01 dump fix; C02; C15 reserve rule
- **Risks:** The PLAN-flag re-dig trap. Brood crushed under fill. Situational use.
- **Key files:** `sim/Materials.h:38`, `sim/Nest.cpp:426-489`, `sim/Nav.cpp:141-161`, `sim/AntBehavior.cpp:248-264,766-776`, `sim/Ant.h:17`

### 29. Documentary Watch Mode, Director 2.0 and captions (C44)

*Auto speed races through calm and drops to 1x on contact; the Director frames shots; captions tell true numbers.*

- **Theme / tier:** Story, Camera & Atmosphere / quick-win · **Effort:** M · **Impact:** medium
- **Why it matters:** The cozy headline. It also gives decision time back: storm warnings last 0.56 s at 32x, and the first days are empty.
- **Player decisions:** Mostly watching. The captions expose planning numbers.
- **Design:** (1) Watch Mode (S, presentation-only). Calm: 16× at night, 8× by day. Tension, 2×: storm warned, an open Episode, a threat flag, starving >0.2, a chamber >10% water. Contact, 1×: a bite ring or Episode Contact in the last 300 ticks, an intruder inside, the nursery or royal chamber >18% water, queen <50% hp, a flight, a bird dive near the nest. Stay at 1× for ≥20 s after contact, then double every 3 s; never unpause; one SpeedGovernor with C07. (2) Director 2.0 (M): stories carry a subject; cut to a creature only when its ETA is under 1 h; hold 4 s on the aftermath; zoom by shot (raid 3-4, fight 5, ant 8-10); birds followable; Documentary / Drama / Follow-my-ants styles. (3) Captions (S): 25-30 templates with live numbers ('Nursery 18 cm down at 9 °C: brood grows at 39% speed'), never repeated within 10 min. Idle attract mode after 3 min.
- **Prerequisites:** C27 Contact events; C07 SpeedGovernor; C53 camera tween
- **Risks:** Speed flapping (hysteresis). The Director fighting the player's camera.
- **Key files:** `app/Game.cpp:100-116,152-169`, `app/Director.cpp:20-89`, `ui/Hud.cpp:110-113,239-322`, `sim/SimEvents.h:14-21`

### 30. Idle Hands: wanted vs working and the ready reserve (C15)

*Every slider becomes legible: wanted vs working, the real blocker, a role spotlight, and idle ants as a reserve.*

- **Theme / tier:** Colony Command / quick-win · **Effort:** S · **Impact:** medium
- **Why it matters:** 55-80% of workers rest, and slider effects are invisible, which is partly why player policies failed in the playtest. It costs S and is presentation-only.
- **Player decisions:** Read why a task is at 0; see what each order spends from the reserve.
- **Design:** Colony::lastWant[] (unsaved), recomputed every 90 ticks. Manage tab: a two-tone bar under each slider, 'Foraging · wanted 31 · working 28'. At 0 it gives the real reason: 'too cold: 5 C, Black Garden Ants need 6.4 C', raining, night, sealed, recalled, 'nothing reachable to dig', 'no dump spot reachable'. Headline: 'Resting 98 of 137 · ready reserve'. Spotlight: hovering a legend row dims the others to 0.45 and outlines that role; click pins; a chip reads '12 of 28 on screen' with an edge arrow. 3×3 job glyphs at zoom ≥6; the inspector explains why an ant rests. Rule for all later verbs: Muster, Guard, Fill and Cluster draw from Rest first, shown as 'reserve 98 → 61 (muster 25, fill 12)'.
- **Risks:** Keep the alpha tag 254 when dimming sprites. No orders of its own.
- **Key files:** `sim/Colony.cpp:479-482,649-682`, `ui/Panel.cpp:385-403`, `ui/Hud.cpp:326-358`, `render/EntityDraw.cpp:24-40`

### 31. Keeper's Hand: a banked daily care allowance (C22)

*Drop seeds or a mealworm outside or inside, or water the ground: a lifeline and a nudge, never a cheat.*

- **Theme / tier:** Keeper's Corner / expansion · **Effort:** M · **Impact:** medium
- **Why it matters:** Feeding your ants is the heart of real ant-keeping. It rescues founding queens and small first-winter colonies, and Wild sets the allowance to 0.
- **Player decisions:** Bank or spend; outside (cheap, a visible trail, rots, weather-gated) or inside (double cost, instant stores); water for faster digging against cave-in risk.
- **Design:** Keeper tool (F) with Seeds / Mealworm / Water. Tokens refill at the day change: Natural +1 (cap 3), Cozy +2 (cap 6), Wild none. They are banked, never lost. SEEDS (1 token): 12 SEED cells = 24 food × seedBonus; they never rot outdoors. MEALWORM (1): 8 INSECT cells = 32 food; rots outdoors. INSIDE DROP (+1): food onto floorSpot() in a chamber, counted as stores at once; one mealworm feeds a lone founding queen about 20 days. WATER (1): 50 WATER cells in a radius-5 splash; the cursor previews the cave-in band and warns when a chamber lies within 20 cells. Drops skip plant stems and entrance cells. An optional heat mat (1 token) adds +5 C within 20 cells for a day; it backfires in summer (>38 C ×0.4). Scale: ~32 food against ~700/day spring income.
- **Prerequisites:** C01 nurse and stem fixes; C02; C13 token rates
- **Risks:** Becomes a chore if tokens expire, a cheat if gifts scale with the colony.
- **Key files:** `sim/Commands.h`, `sim/Events.h:48`, `sim/Colony.cpp:139,288,291`, `ui/GameUi.h:28`, `app/Game.cpp:352,369`

### 32. Heirs, orphan males and outposts (C36)

*Keep heir princesses as insurance, give orphaned colonies a last flight, and found forward outposts.*

- **Theme / tier:** Queens, Flights & Legacy / expansion · **Effort:** L · **Impact:** medium
- **Why it matters:** A clean insurance-versus-legacy trade renewed every year. Outposts are real spatial strategy built mostly on existing per-entrance code.
- **Player decisions:** How many heirs to withhold from the flight; where to found an outpost (reach against another door to guard and winter logistics).
- **Design:** Phase 1 (M): with Royal Brood, 'Keep heirs 0-3' withholds that many princesses at launch (0.4/day each; renew yearly). If the queen dies, promote() runs after 1 day using C34's succession code. Monogyne species accept her at 50% per daily try (3 tries); polygyne species (Formica, Solenopsis) always accept. With no heir, after 4 queenless days 3% of nurses lay male eggs for a last flight. Phase 2 (M): cmd::foundOutpost(x) needs ≥110 cells from entrances, a site within forage range + 80, 30 food, max 3. It builds an entrance, an 18-26-cell shaft, a 7×4 granary and a 7×4 gallery, excluded from the 4/6 cap. Abandoning spills the food for cleaners to haul home. Phase 3 (L): budding needs a queens list (~12 sites); defer.
- **Prerequisites:** C11; C34; N2; C01 mole fix
- **Risks:** Heirs duplicate succession unless C34 owns it. Budding refactor.
- **Key files:** `sim/Colony.cpp:256-262,699-723`, `sim/Nest.cpp:147-180,411`, `sim/Data.h:42-52`, `ui/Panel.cpp:385-453`

### 33. Nemesis predators and the Hunt (C40)

*Spiders that escape return named, scarred and stronger, until you hunt them down.*

- **Theme / tier:** Story, Camera & Atmosphere / expansion · **Effort:** M · **Impact:** medium
- **Why it matters:** A strong emergent-story device. The Hunt verb (lose 2-6 workers to end a recurring threat) is a real decision on a frequent threat.
- **Player decisions:** Hunt now at a cost, or prepare the side it comes from.
- **Design:** Phase 1 (M): a Spider or Centipede that exits alive after eating ≥1 ant becomes a Nemesis {type, name from a 24-entry table via hash(seed, serial), side, visits, kills, scar}. If it left below 60% hp it loses a leg (drawn) and moves ×0.9. After 3+ days away, the next rolled spider or centipede is that nemesis (deterministic substitution, no new dice), arriving from its side. Each visit: hp ×1.2 (55→66→79→95), appetite +1, lurk +0.05, patrol centred where it last fed. It retires after 4 visits. A kill gives a 'NEMESIS SLAIN' banner and a trophy marker. Max 2 active; off under Cozy. Phase 2 (M): cmd::huntCreature sets c.hunted, forcing a threat: up to 12 defenders plus soldiers kill it in ~150 ticks at ~2-6 workers, paying 12-16 food. Drop lairs and avoid zones.
- **Prerequisites:** C01 leave-means-leave; C27; C13 Cozy toggle
- **Risks:** Without Hunt it is only a difficulty bump.
- **Key files:** `sim/Creatures.h:34-55`, `sim/Creatures.cpp:295,322-327,365`, `sim/Events.cpp:108-110`, `render/EntityDraw.cpp:78-86`, `io/SaveNative.cpp:129-143`

### 34. Performance headroom: ant bins and honest speed (N6)

*Per-tick ant column bins, a 1500-ant benchmark and an honest effective-speed chip.*

- **Theme / tier:** Foundations & Fixes / foundation · **Effort:** M · **Impact:** medium
- **Why it matters:** Colonies of 800+ ants already run at 1000-1500 ticks/s against the 1920 needed for 32x, and the backlog is dropped silently. C01 makes colonies bigger. It is a hard prerequisite for C20 phase 2, C37 and C39.
- **Player decisions:** None. It keeps 32x real.
- **Design:** An ant column bin grid (80 buckets × 16 columns) rebuilt once per tick. Ant indices are iterated in ascending order so float sums stay bit-exact. It is used by Creatures::antsBite, biteAnt, preyNear and the mole loop; today every creature scans every ant each tick (Creatures.cpp:196-226, 478-490). Add bench.colony_1500 and bench.snapshot. The clock card shows '32× → 21×' when Game::advance drops the backlog (Game.cpp:113-114), with tps_ already measured. Cap C46 skip-ahead by wall time.
- **Prerequisites:** C05 harness
- **Risks:** Iteration order must match today's, or the fingerprint shifts.
- **Key files:** `sim/Creatures.cpp:196-233,373-387,478-490`, `app/Game.cpp:105-116,644`, `tests/cpp/ColonyTests.cpp:163-214`

### 35. Card stack manager and Keeper's Book shell (N10)

*One layout budget for HUD cards, plus a full-screen book overlay instead of a seventh panel tab.*

- **Theme / tier:** Clear Information & UI / foundation · **Effort:** S-M · **Impact:** medium
- **Why it matters:** The tray, Brief, trial card, rank card, Field Notes, Season Page and Last Stand card all claim 'under the colony card', and the 6-tab panel uses 316 of 324 px.
- **Player decisions:** None. It prevents clutter.
- **Design:** A card-stack manager with priority (alerts > Brink > Brief/trial > rank/season > notes), collapse to one-line chips, at most 3 expanded, and notices starting below the stack. A Keeper's Book overlay on Layer::Popup (J) with Guide / Colony / Remembrance / Keepsakes sections, backed by appData/keeper.json, hosts C41's Hall, C42, C43's shelves, the C23 Run Report and C53 unlocks.
- **Risks:** Must land before C07, C12 and C18 cards multiply.
- **Key files:** `ui/Hud.cpp:196-235,362`, `ui/Ui.h:18`, `ui/Panel.cpp:103-133`, `app/Settings.cpp`

### 36. Colony ranks (doctrine tree deferred) (C30)

*A rank ladder from Hollow to Metropolis with live checklists that ask for breadth, not headcount.*

- **Theme / tier:** Goals, Progression & Challenge / expansion · **Effort:** M · **Impact:** medium
- **Why it matters:** A medium-term goal ladder with celebrated promotions that teaches the game: survive a winter, repel a raid, dig deep.
- **Player decisions:** Which checklist line to chase next.
- **Design:** Ranks never drop; each promotion brings a banner, a major line and +100 × rank score. Hollow (Packed Walls). Hamlet: 40 ants, a finished nursery and granary, 60 food (Strong Trails, Royal Jelly). Village: 120 ants, 1 exam at ≥1★, depth ≥120 (Weather Sense, Thermo, Flood Instinct). Town: 300 ants, 2 entrances, a raid or centipede episode with <10% losses (Soldier Caste, Dry Granary, Deep Excavation). City: 700 ants, 2 exams, stores at the Brief target, depth 250 (Aphid Herding, Royal Brood). Metropolis: 1500 ants, a 20+ alate flight, 3 exams (prestige). A rank card shows 3-4 live lines. Grandfather old saves from owned upgrades and pop. Don't gate chamber sizes. Retune after C01; Cozy eases thresholds.
- **Prerequisites:** C01; C12; N2; N8
- **Risks:** Gating can frustrate cozy players. Exclusive doctrines wait for real capstone content.
- **Key files:** `sim/Colony.cpp:26-38,340-343`, `ui/Panel.cpp:457-497`, `sim/Story.cpp:279-293`

### 37. War parties: raid the rival for brood (C39)

*The only offensive verb: time a siege on a weakened rival and bring home foreign pupae.*

- **Theme / tier:** Rivals & Territory / later · **Effort:** L · **Impact:** medium
- **Why it matters:** Timing, commitment and a keepsake reward (striped foreign workers), opt-in for strategy players.
- **Player decisions:** When to strike (after their failed raid, a flood or a mole), how many to commit, brood or food.
- **Design:** Needs C20 phase 2. A siege at the mound, with no rival interior. cmd::launchWarParty(pct 10-40, target Brood or Food) plus recall; Task::Raid. The party (idle soldiers + the oldest foragers) musters for 450 ticks, then marches ~6 h for 450 cells. The rival spawns defenders (hp 2.4 × strength) 1 per 15 ticks up to min(soldiers + 0.3·workers, 2 × attackers). After 120 ticks with no defender standing, raiders carry off abstract pupae (cap 20 per raid), which eclose as foreign workers. Conquest: ≥15 hold the mouth for 300 ticks with rival soldiers at 0, and its queen dies. Return at 50% losses, when loaded or after 0.5 day. +40 tension per raid.
- **Prerequisites:** C20 phase 2; N6; C05
- **Risks:** Farm loop; caps and retaliation needed. End of the longest dependency chain.
- **Key files:** `sim/Commands.h`, `sim/Ant.h:17,27-86`, `sim/Colony.cpp:557,640-690`, `render/EntityDraw.cpp:169-170`

### 38. Honeypot repletes and majors (C31)

*A larder share slider makes living, rot-proof stores; polymorphic species get Majors with idle jobs.*

- **Theme / tier:** Living Biology & Species / expansion · **Effort:** L · **Impact:** medium
- **Why it matters:** Repletes are an insurance-versus-growth choice with a dramatic loss when a mole hits the larder. Brood recycling, the S gem, ships in C01.
- **Player decisions:** Larder share against workforce; where to keep repletes.
- **Design:** (1) Repletes (M; Camponotus, Lasius): Caste::Replete via a 'Larder share' slider (0-20%). Cost 4 meals, upkeep 0.3, speed 0.04; she settles in a Food chamber and stores up to 10 units in Ant::reserve. She absorbs one FOOD cell per 600 ticks while stores exceed 2 days of upkeep, and nurses draw from her when foodCells is empty. Rot-proof, but a mole or cave-in kills her and spills HONEY. 10 repletes ≈ 7 meadow-winter days for 150 workers. (2) Majors (S): for Messor, Camponotus, Solenopsis and Formica, the Soldier caste becomes 'Major' with an idle job (mill, door-keep at 0.11/tick within 3 cells, dig 1.6×). (3) Protein/sugar waits for the plant fix. Drop continuous size.
- **Prerequisites:** C01; C05; C21 for milling
- **Risks:** Repletes drained by nurses if the leak returns. Check upkeep and allocate exclusions.
- **Key files:** `sim/Ant.h:12`, `sim/Colony.cpp:40-47,291-328,547-555`, `sim/AntBehavior.cpp:584-596,655-658`

### 39. Species signatures (C21)

*One player verb plus one passive per species, so a species choice becomes an opening.*

- **Theme / tier:** Living Biology & Species / expansion · **Effort:** XL · **Impact:** medium
- **Why it matters:** Species blurbs promise behaviours that don't exist; today the six species differ only by multipliers.
- **Player decisions:** Night or day shift (birds against cold nights), clearing radius (spiders against heat), thatch labour, milling against rot.
- **Design:** Phase 1 (L, no plant dependency): N4's price table. Camponotus Night shift via cmd::setForageShift (night gate: daylight <0.35 and T ≥5.6 C; no birds at night), and carpenter ROOT digging at 140 ticks with REINF neighbours. Formica defenders reach 5 cells. Solenopsis swarm ×1.4, and brood with 3+ adults nearby rafts. Messor and Pogonomyrmex score seeds at 0.5× distance in scanFood. Phase 2 (after N9): Messor milling SEED→BREAD (worth 3.2); seeds sprout in wet granaries; Pogonomyrmex clearing radius 0/15/30 (cancels spider lurk, +1.5 C); Formica THATCH +0.04 C per cell, cap +5 C. Every verb costs exposure, food or time, never headcount.
- **Prerequisites:** C01; C05 LUT re-bless; N9
- **Risks:** Any new material changes the colour LUT hash. Keep seedBonus for adults (goldens).
- **Key files:** `sim/Data.h:42-52`, `sim/Data.cpp:90-147`, `sim/Colony.cpp:84-90,479-482`, `sim/AntBehavior.cpp:359-377,640-641,754`, `sim/Materials.h`

### 40. Food freshness by type (N5)

*Insects rot and seeds and honey keep, so 'what to bank for winter' becomes a decision.*

- **Theme / tier:** Living Biology & Species / expansion · **Effort:** S-M · **Impact:** medium
- **Why it matters:** Stores are about 100% insects today. Freshness gives harvesters, aphid farmers and repletes their identity in snow biomes.
- **Player decisions:** Hunt or harvest before winter; where granaries go; whether to buy Dry Granary.
- **Design:** Use the FOOD cell's unused moist byte as an age counter. It is saved in the binary tail and row-local in moisturePass. Insects, worms and berries in the nest turn to WASTE after ~3 days (6 with Dry Granary, which becomes per-granary instead of world-wide). Seeds, grain and honey keep. Gate the neighbour rot check (moist[i+W] > 215) or keep the counter under 200. Show freshness on the C16 card and in the C06 forecast. Only the fingerprint changes.
- **Prerequisites:** C01; C06; C21 seed preference for it to matter
- **Risks:** Could deepen famine. Tune on replicates; Cozy can slow rot.
- **Key files:** `sim/Physics.cpp:228,349-356`, `sim/Colony.cpp:291-307`

### 41. Colony score, Records Book and Feats (C23)

*A transparent score, per-pair records, retire-on-a-high and a Run Report give runs a finish line.*

- **Theme / tier:** Goals, Progression & Challenge / expansion · **Effort:** M · **Impact:** medium
- **Why it matters:** Motivation and a graceful ending, which don't exist today. Feats that teach physics tricks.
- **Player decisions:** When to retire; which pair to chase a record on.
- **Design:** Score on the clock card, never decreasing. Each day adds pop/10 + born/5 + alates × 5. Add 100 × stars × tier per exam and +200 per Comeback. At the end add peak/2, plus 10% for retiring with the queen alive and pop ≥50% of peak. Multiply by the C13 hardship multiplier and the C26 mode factor. Orphaned colonies accrue ×0.25. records.json per biome × species (no cross-biome factors): best score, peak, days, exams, depth, plus the ant series for a ghost line; a mid-run 'New record' notice. Retire (with confirm): the score freezes and the Run Report opens. 20 feats evaluated app-side (Dry Feet, Warm Cradle, Spider Slayer, Deep Delver, Royal Wedding, Phoenix...), unlocking cosmetics and trials only.
- **Prerequisites:** C12; N3/C34; C26
- **Risks:** Ant-days reward plateaus. Dozens of feats become noise.
- **Key files:** `sim/Colony.cpp:725`, `app/Game.cpp:119,328`, `ui/Menu.cpp`, `ui/Panel.cpp:263,535-560`

### 42. Field Notes onboarding (campaign later) (C29)

*About ten unforced lessons that tick off as you act and teach rules nobody would guess.*

- **Theme / tier:** Goals, Progression & Challenge / expansion · **Effort:** M · **Impact:** medium
- **Why it matters:** The cheapest retention gain. New players never learn that upgrades starve larvae or that winter needs a stockpile.
- **Player decisions:** None. It makes the existing levers usable.
- **Design:** Phase 1 (M): a cream card with ~10 lessons polled every 0.5 s from state, with numbers pulled from tables: meet the queen, read an ant, dig a tunnel, store food, time controls, move a slider, the first storm warning (drop to 1× once, explain the 0.12-day lead), the first threat (defenders, Soldier Caste), the first affordable upgrade ('upgrades eat the same food as larvae'), and the autumn d7 Brief ('Lasius stop foraging below 6.4 C'). It replaces the two start notices. Bitmasks in settings.json. A 'Start a guided colony' option: spring, a Gentle pair, set-pieces ×0.3. Phase 2 (L, later): 'A Year in the Meadow' as chained TrialDefs.
- **Prerequisites:** C13 ratings
- **Risks:** Lessons churn if built before the verbs settle.
- **Key files:** `app/Settings.h`, `ui/Hud.cpp:101-131,196-235`, `app/Game.cpp:79-81,532`, `ui/Menu.cpp`

### 43. Guard posts (C38)

*Small guard chambers on the invaders' path to the nursery make an honest chokepoint puzzle.*

- **Theme / tier:** Rivals & Territory / expansion · **Effort:** M · **Impact:** low
- **Why it matters:** Invaders follow the shortest F::BROOD path, so post placement, nursery distance and idle soldiers are visible spatial decisions.
- **Player decisions:** Where to place posts; soldiers on guard against digging.
- **Design:** ChamberType::Guard, size S only, centre ≤45 cells below the surface and ≤50 F::OUT steps from an entrance; never auto-planned. F::GUARD is computed on demand (every 120 ticks, only when a Guard exists) and never added to Nav's ORDER round-robin, so the fingerprint and bands hold. Without threats, up to floor(cells/6) soldiers rest on F::GUARD. With threats, soldiers within 12 cells are 'prepared': ×1.3 damage. The chamber row shows 'covers entrance N'. Cost: guard soldiers dig 0. Door-keepers come later, as a Camponotus signature.
- **Prerequisites:** Soldier Caste; C08; C20 phase 1
- **Risks:** Raids and centipedes come only ~4 times a year. Spiders never enter the nest.
- **Key files:** `sim/Nest.h:20`, `sim/Nav.cpp:48-166`, `sim/Colony.cpp:684-688`, `sim/AntBehavior.cpp:638-658`

### 44. Social immunity: mould, grooming and the midden (C45)

*Neglected corpses mould and contaminate damp chambers, so hygiene and midden placement matter.*

- **Theme / tier:** Living Biology & Species / expansion · **Effort:** M · **Impact:** low
- **Why it matters:** It gives the Midden, cleaners and galleries real stakes and turns nest layout into a puzzle. Mould shows ~0.4 day before infection rises.
- **Player decisions:** Midden distance, damp or dry chambers, quarantine, hygiene effort.
- **Design:** An in-nest CORPSE outside a Midden advances a mould timer in its moist byte (+1 at p 0.45 per pass, ×2 beside walls >200). At 110 (~0.43 day) it turns mouldy. Chamber contamination approaches min(1, 0.15 × mouldy + 0.01 × WASTE) at 0.5/day; a Midden within 30 cells of the nursery adds 0.1. Ants gain infection at 0.6 × c × moistMul per day; grooming removes 0.4/day. Above 0.5 they are slower; at 1 they die 'of fungus'. Brood in c >0.4 die at 0.3/day without 1 nurse per 8. Verbs: Hygiene slider, cmd::setQuarantine, the Hygienic Behaviour upgrade. Disease setting Off / Mild (default) / Natural.
- **Prerequisites:** C01 cleaner loop; C13 Cozy; C05 LUT re-bless
- **Risks:** Compounds the starvation spiral. The change sits in moisturePass, 67% of tick time.
- **Key files:** `sim/Physics.cpp:349-360`, `sim/Colony.cpp:251-255,651`, `sim/Nest.h:28-36`, `sim/Nav.cpp:60-96`

### 45. Living plants: vigour and growth (N9)

*Plants age, grow and regrow vigour, so the surface becomes a living, tunable economy.*

- **Theme / tier:** Living Biology & Species / foundation · **Effort:** M · **Impact:** medium
- **Why it matters:** A hard, unlisted prerequisite for C32, C21 phase 2, C49, C50 and C55. Today plants never grow, and burial is the only way they die.
- **Player decisions:** Indirect: pasture and clearing costs become real.
- **Design:** Plant::vigor (0-1). Aphid sap (C32), clipping (C21), leaf-cutting (C55) and drought lower it; it regrows 0.08/day in spring and summer. Size grows with age toward a cap with no RNG, and is a no-op at dt=0 so construction goldens hold. Food rate × vigor. Re-raster the flora only on 0.05 size steps. Optional JSON keys that hashPlants doesn't cover. Rebalance foodRate after the C01 burial fix (about 2.5× plant food).
- **Prerequisites:** C01 plant-burial and dry-spell fixes
- **Risks:** Fingerprint re-bless. Surface supply was not the winter bottleneck.
- **Key files:** `sim/Plants.h:20-31`, `sim/Plants.cpp:180-217`, `io/SaveNative.cpp:185-206`

### 46. Named ants and the notable cast (C41)

*Deterministic names, adopted favourites, deed counters, titles and obituaries.*

- **Theme / tier:** Keeper's Corner / expansion · **Effort:** M · **Impact:** medium
- **Why it matters:** High attachment and watchability for little effort. An adopted forager makes every spider visit personal.
- **Player decisions:** Near zero. Stakes colour colony-level choices.
- **Design:** name(seed, antId, species) from 96-name per-species pools, with no storage. An editable queen name with a regnal number ('Marigold I'). Heart up to 10 ants; their notices are limited to 1 per in-game hour. Four uint16 deed counters: hauled (forager deliveries only), dug, rescued, fought. Up to 12 notables auto-promoted (the Defender, Brood-Bearer, the Tunneller at 400 cells, Pathfinder, Elder), tuned to 1-3 per season. Obituaries ('Mira the Tunneller, 31 days, eaten by a wolf spider; 412 cells dug'), folded when 3+ die together. Hall of Remembrance in keeper.json. Director weights and serif name tags.
- **Prerequisites:** N10; C03 (optional)
- **Risks:** Notice spam. Favourites lost in mass-death lines.
- **Key files:** `sim/Ant.h`, `sim/AntBehavior.cpp:233,288,579`, `sim/Creatures.cpp:128-144`, `sim/Story.cpp:126`, `ui/Hud.cpp:592`

### 47. While You Were Away: digest, skip-ahead and desk mode (C46)

*A warm digest of missed moments, skip-to-dawn that stops when you're needed, and an always-on-top desk window.*

- **Theme / tier:** Keeper's Corner / expansion · **Effort:** M · **Impact:** low
- **Why it matters:** The sim runs unfocused and players miss raids. Pacing control for the dull first days and the snow winters.
- **Player decisions:** When to skip ahead.
- **Design:** (1) Idle digest after 3 min with no input: pop change, births and deaths with the top 3 causes, food change, and up to 5 pinned moments. (2) A 'Previously in <colony>' card on Continue. (3) Skip ahead (to dawn / 1 day / 3 days) at a 40 ms per-frame budget behind a progress bar, capped at 20 s wall time. It stops and pauses on queen hp <50%, starving >0.3, a new major Bad story, or a nuptial flight, sharing its rules with C07 and C44. (4) Desk mode (F8): always-on-top 480×320, HUD hidden, Director at 1×. No real-time offline catch-up.
- **Prerequisites:** C07 governor; N6 for large colonies
- **Risks:** Skip is slow at 800+ ants (wall cap).
- **Key files:** `app/Game.cpp:105-140,299,416`, `platform/Win32.cpp`, `app/Settings.h`

### 48. Dominion match mode (C51)

*An opt-in 25-50 minute match against a rival with territory, conquest and endure victories and an end screen.*

- **Theme / tier:** Rivals & Territory / later · **Effort:** M · **Impact:** low
- **Why it matters:** A real win and defeat for strategy fans. Its fun is borrowed from C20, C37 and C39.
- **Player decisions:** Which victory path to pursue.
- **Design:** SimOptions.mode = dominion, persisted in meta; it forces a Territorial or Warlike rival. A Goals card with 3 bars is evaluated at dawn. Victory: own ≥50% of the columns for 10 dawns, the rival falls (C39), or endure 2 winters with the rival alive and ≥40% territory. Defeat: the queen dies with no princess. End screen: days, peak, a territory-% line, top causes and 'Play this seed again' (randState from cyrb128(seed+':run')). A finished match stops autosaving. The rival starts with 20/40/80 ants at 560/450/360 cells. The Yard campaign is dropped.
- **Prerequisites:** C20 phase 2; C37; C39; C04/C26
- **Risks:** Just a timer if its prerequisites are passive.
- **Key files:** `sim/Sim.h:32-42`, `sim/Colony.cpp:538-546`, `ui/Menu.cpp`, `ui/Hud.cpp`

### 49. Seed garden (terrarium later) (C50)

*Plant from your stores and watch trees grow over 1.5 years, with roots that block future tunnels.*

- **Theme / tier:** Keeper's Corner / later · **Effort:** L · **Impact:** low
- **Why it matters:** Living-sim charm plus a placement puzzle: roots against short forage trips and aphid range.
- **Player decisions:** What and where to plant; root spread against planned tunnels.
- **Design:** A Plant tool spends stores: grass 2, flower 4, tall grass 6, bush 12, oak 30, apple or fig 60. Planted plants start at size 0.3 and grow without RNG (grass 3 d, flower 5, bush 10, tree 60) and fruit at ≥0.6. Growth × root-zone moisture (×0.4 dry, ×1 moist, ×0.7 soggy), so C22 watering matters. Woody roots are carved in 4 stages into soil only; ROOT blocks tunnels and chambers, and the cursor previews the spread. Cap 600 plants. Terrarium becomes a later Sandbox pact.
- **Prerequisites:** C01; N9; C22
- **Risks:** Weak economics once plants survive. The flora re-raster cost.
- **Key files:** `sim/Plants.h:20-31`, `sim/Plants.cpp:86-159,180`, `sim/Commands.h`, `ui/Hud.cpp:445`

### 50. Territory borders and ritual tournaments (C37)

*Foraging claims meadow columns, and stilt-walk tournaments decide breathing borders.*

- **Theme / tier:** Rivals & Territory / later · **Effort:** L · **Impact:** low
- **Why it matters:** Lovely, grounded spectacle and a clear three-way border policy, once a rival exists.
- **Player decisions:** Yield, Hold or Expand per flank.
- **Design:** After C20 phase 2: claim[2][W] from surface Forage and Scout steps, decaying ×0.9/hour (×0.97 in winter). A column is owned when its claim is >3 and >1.6× the rival's. Rival-owned columns turn explorers back unless the policy is Expand; recruitment +25% at home. Policies: Yield (range ×0.8), Hold, Expand (range ×1.25, 30% bias toward contested columns, tension +1/day). Tournaments: opposing foragers within 3 cells Display for 200-600 ticks; heads within 15 cells are counted every 60 ticks (soldier 2, defender 1.5); three 1.5:1 counts win and halve the loser's nearby claims. Show a '7 vs 4' chip and an owner strip.
- **Prerequisites:** C20 phase 2; N6
- **Risks:** Meaningless without a rival. A low-frequency policy.
- **Key files:** `sim/AntBehavior.cpp:526-531,752-772`, `sim/Colony.cpp:630-635`, `render/Overlays.cpp`

### 51. Bless tool, gameplay regression tests, fate stream and headless harness (C05)

*Rebaseline instead of ruleset flags; commit the Linux harness; give weather and events their own RNG.*

- **Theme / tier:** Foundations & Fixes / foundation · **Effort:** M · **Impact:** high
- **Why it matters:** A force multiplier. Commands reshuffle storms today (58.9% vs 40.3% clear weather on the same seed), so single-seed balancing is meaningless, and Trials, Ironman and rewinds can't repeat a world.
- **Player decisions:** None. It enables fair retries.
- **Design:** (1) AntTests --bless rewrites the fingerprint and can regenerate the worldgen and nest goldens with a diff summary; move golden.* into a 'legacy' group once worldgen changes. (2) Gameplay tests, 6 seeds headless in about 1-2 min: meadow keeps ≥40% of peak through winter 1 in ≥4/6; the founding queen is alive with ≥8 workers on d15; nurse waste <10%; ≥2 entrances at 400 ants; leaving spiders kill 0. (3) Sim::fate (sfc32) for Weather::pickNext/update and the Events dice, saved as 'fate'; old saves seed it from seed + tick. (4) Commit the scratch harness as tools/headless (CMake, simdriver, runs2.sh, compare.py), #ifdef _WIN32 at 5 spots, CI for non-bench groups, a portable log for Rng::expo.
- **Risks:** The fate stream re-blesses once. Linux runs differ by libm (statistical comparisons only).
- **Key files:** `tests/cpp/TestMain.cpp`, `tests/cpp/SaveTests.cpp:195-213`, `sim/Sim.cpp:41-65`, `sim/Weather.cpp`, `sim/Events.cpp`, `core/Rng.cpp`

### 52. Save hygiene, run-config block and save slots (C04)

*Keep v2 but add app-state ext, a tagged trailer, persisted run config and per-colony slots.*

- **Theme / tier:** Foundations & Fixes / foundation · **Effort:** M · **Impact:** medium
- **Why it matters:** A cozy colony can sit beside a challenge run, and dead colonies stop overwriting the last good save. load() rebuilds SimOptions from seed, biome and species only, yet pacts, modes, trials, heritage and rival tier all need persisting.
- **Player decisions:** None directly.
- **Design:** Drop the 'v3' rewrite. (1) Hygiene (S): 'schema' and 'build' keys; Snapshot.ext JSON for app state (names, pact, goal progress); an append-only tagged trailer ([fourcc][len][bytes]) for future grids; a persisted run-config block (pact, mode, trial, heritage, rival tier). Rule: write new keys only when non-default. (2) Slots (M): colonies/<seed>-<createdMs>/{colony.antsave, .prev, info.json} with a one-time migration, write-then-rotate, dead colonies archived, and a menu slot list ('saved 3 min ago'). Merge with C26 phase 1. (3) A committed native v2 fixture test.
- **Risks:** Migrate the old autosave paths carefully. The fingerprint hashes the whole JSON.
- **Key files:** `io/Save.h`, `io/SaveNative.cpp:251,399-419,657-698`, `app/SaveWorker.cpp:26-58`, `app/Game.cpp:255-332`, `ui/Menu.cpp:83-104`

### 53. Leafcutter ants (prestige unlock) (C55)

*A seventh species that farms fungus gardens from leaf parades.*

- **Theme / tier:** Living Biology & Species / later · **Effort:** XL · **Impact:** low
- **Why it matters:** Potentially the deepest farm in the game, with great leaf parades, but it is a second economy on four unbuilt systems.
- **Player decisions:** Garden siting by wall moisture, keeping waste away, pacing the cut.
- **Design:** A weight-0 'atta' species (goldens safe), tropical first, unlocked by a goal. Foragers cut claimed plants (C32) at 120 ticks per LEAF, costing 0.004 vigor (regrows 0.08/day). ChamberType::Garden (depth 25-200) holds scalar fungus (cap 0.6 × cells) and mould. Each leaf becomes 1.5 fungus over a day at wall moisture 120-210 and 22-30 C (×0.3 otherwise). Mould +0.2/day above 225 or near waste; gardeners weed 0.5/day. Larvae and the queen eat only fungus.
- **Prerequisites:** C21; C45; N9; C32
- **Risks:** Feasibility rated hard. Relies on the most opaque model, moisture.
- **Key files:** `sim/Data.cpp:164-172`, `sim/Nest.h:20`, `sim/Plants.cpp`, `sim/Colony.cpp:439-447`

### 54. Field Guide (C42)

*A journal of ~60 entries filled by watching; deeper tiers reveal real numbers and tactics.*

- **Theme / tier:** Keeper's Corner / later · **Effort:** L · **Impact:** low
- **Why it matters:** It makes watching productive and teaches hidden rules (the 6.4 C forage gate, when a spider gives up) as earned knowledge.
- **Player decisions:** None.
- **Design:** About 60 entries in the Keeper's Book (J), stored per profile. SPOTTED: on screen for 1 s at zoom ≥2.5; the page shows a sketch cropped from your own first sighting. STUDIED: 10 s at zoom ≥4 (or 5 s followed); adds live numbers ('Wolf spider 55 hp, bite 2.6'). UNDERSTOOD: witness the defining outcome via a typed fact; adds a tactic line. A completed category unlocks a cosmetic. Blurbs of ~40 words.
- **Prerequisites:** C03; N10
- **Risks:** Camera-parking busywork. Content cost.
- **Key files:** `app/Journal.h (new)`, `render/Camera.h:26-27`, `ui/Ui.h:18`

### 55. Sister mounds and the queen lifeline (C35)

*Established daughters dot your meadow and can send a princess when your line ends.*

- **Theme / tier:** Queens, Flights & Legacy / later · **Effort:** L · **Impact:** low
- **Why it matters:** A sweet payoff for the flight. The lifeline is one sharp decision.
- **Player decisions:** Request a queen at a cost to the sister.
- **Design:** Each established daughter (C11) lands at entrance.x + windDir·wind·U(150,500), at most 4 per world. SisterNest {name, x, pop, kin} grows logistically each day (r 0.08 in spring and summer, K 60-250 from nearby plants) and appears after 8 days as a spoil mound with 2-6 cosmetic ants. Competition is shown and capped at 25% of nearby prey. Lifeline: queenless with no heir, cmd::requestQueen on a sister (pop ≥80, kin ≥0.5) costs her 30% and sends a real princess across the surface. Kin -0.25 a year. No hand-over or ruins.
- **Prerequisites:** C11; C36 phase 1
- **Risks:** 'Gentle competition' is invisible or a hidden tax.
- **Key files:** `sim/Colony.h`, `sim/AntBehavior.cpp:686-698`, `render/Overlays.cpp:27-64`

### 56. All player actions through cmd:: with a command log (C02)

*Route the sliders through cmd:: and log every command with its tick, so outcomes can credit orders.*

- **Theme / tier:** Foundations & Fixes / foundation · **Effort:** S · **Impact:** medium
- **Why it matters:** S and zero breakage. Land it before any new verb so all of them log the same way. It powers Episode orders, the autopsy, dilemma effects and later replay.
- **Player decisions:** None.
- **Design:** Add cmd::setPriority (clamped 0-2) and cmd::setSoldierRatio (0-0.5); Panel.cpp:400-403 slides a local copy and calls them on change. Sim::CommandLog of CmdRec{tick, seq, op, i[3], d[2]}, appended by every cmd:: with its result. Coalesce slider records within 60 ticks, and paint points into one stroke per mouse-down. Log io::snapshot as op=Snapshot, since finishLoad runs on the live sim. Dev keys mark the log tainted. Save the last 256 records as meta 'orders', only when non-empty. Lockstep replay test.
- **Risks:** None if 'orders' is written only when non-empty.
- **Key files:** `sim/Commands.h:13-30`, `sim/Commands.cpp`, `ui/Panel.cpp:390-403`, `app/Game.cpp:350-362`, `io/SaveNative.cpp:657-664`

### 57. Nest timelapse (instant replay deferred) (C54)

*Play back your nest growing from day 1 as a sidecar timelapse.*

- **Theme / tier:** Story, Camera & Atmosphere / later · **Effort:** M · **Impact:** low
- **Why it matters:** A uniquely ant-farm long-play payoff and a free reel generator, cheap at M.
- **Player decisions:** None.
- **Design:** An app-side recorder every 2 in-game hours: a 2-bit class per cell below minSurf-20 (solid / open / water), plus colTop, pop, brood, hour and weather. XOR, RLE and gzip with a keyframe every 48 frames, about 0.1-1.5 MB a year, written as a <save>.antlapse sidecar. The viewer in the Story tab rebuilds the terrain from the seed and plays 0.5-4 s per day with a scrub bar, plaque, Episode banners and a then-vs-now split.
- **Risks:** Sidecar desync on import (graceful: no timelapse).
- **Key files:** `app/Game.cpp:628-630`, `app/SaveWorker.h`, `render/WorldView.cpp`, `ui/Panel.cpp:296`

### 58. Colony Book: names, season notes, annals, farewell (C43)

*Colony and queen names, season recap cards, a Legend, and a dignified farewell page.*

- **Theme / tier:** Keeper's Corner / later · **Effort:** L · **Impact:** low
- **Why it matters:** Meaning and pacing for long colonies. The S colony-name part is a prerequisite for C11 lineage.
- **Player decisions:** None.
- **Design:** (1) Names: from the nearest tree, flower or landform plus the biome ('Goldenrod Rise'); queen 'Marigold I'; renamable chambers; shown on the card, Continue and obituaries. Ship this S part early. (2) A season Field Notes card, titled from the dominant Episode, with sparkline, births and deaths, filed in the Book and deferred during threats. (3) Annals in story meta, shown as a Legend. (4) A farewell page on death or line end, sharing N3.
- **Prerequisites:** C04; C27; N10; N3
- **Risks:** Cards interrupting crises.
- **Key files:** `sim/Story.h:35-58`, `io/SaveNative.cpp:219-235,367`, `ui/Hud.cpp:166-167`, `io/Save.h:20-24`

### 59. Procedural ambience and information cues (C47)

*Wind, rain, temperature-tuned crickets, an underground hush, and cues you can play by ear at 16x.*

- **Theme / tier:** Story, Camera & Atmosphere / later · **Effort:** L · **Impact:** low
- **Why it matters:** The game is silent. Audio carries information at high speed.
- **Player decisions:** None.
- **Design:** Enable the SFML audio feature (miniaudio). One SoundStream at 44.1 kHz reads atomics: wind (pink noise 0.15 + 0.6 × wind, panned), rain (rain^0.7), crickets at 7T-30 chirps/min, dawn birds, and an underground low-pass falling from 8 kHz to 600 Hz with depth. Cues: distance-delayed thunder, dig crunch ≤8/s, banner stingers ≤1 per 3 s, a storm-warning rumble and a contact click. Quiet defaults, per-channel volumes, no device in --shot. Defer the generative music.
- **Prerequisites:** C27/C03 events; vcpkg audio feature
- **Risks:** Synthesis craft: harsh synths ruin cozy. Adds DLLs.
- **Key files:** `vcpkg.json`, `src/audio (new)`, `app/Game.cpp:119-141,628-641`

### 60. Gentle visitors and nest guests (C49)

*Fireflies, meteors, snails, cicada years and nest lodgers on their own RNG stream.*

- **Theme / tier:** Living Biology & Species / later · **Effort:** L · **Impact:** low
- **Why it matters:** Cozy charm and Field Guide prizes. A few small trade-offs.
- **Player decisions:** The cicada race; evict or keep the cuckoo larva or the rove beetle.
- **Design:** A benign roster on Rng(seed+':visitors'), so a visitor never reshuffles a raid. Phase 1 (S, render-only): fireflies on humid summer nights, meteor showers in ~60% of years. Phase 2 (M): snails after rain (6 food), a midden rove beetle (eats waste, skims food, evictable), cicada years (22% of summers, 30-60 nymphs). Phase 3: lycaenid caterpillar tended like a herd; Alcon cuckoo larva.
- **Prerequisites:** C42; C32; C45; N9
- **Risks:** Eye candy without Field Guide goals.
- **Key files:** `sim/Creatures.h:18-27`, `sim/Creatures.cpp:21-68`, `render/Particles.h:37`, `render/Sky.cpp:58`

### 61. Feel pass, formicarium frames and frost on the glass (C53)

*One eased camera tween, real-time effect lifetimes, small juice, frames, and a frost 'no foraging' signal.*

- **Theme / tier:** Story, Camera & Atmosphere / later · **Effort:** M · **Impact:** low
- **Why it matters:** The frame-rate bugs are real annoyances (markers last 2.9 s at 144 Hz). The frost doubles as information.
- **Player decisions:** None.
- **Design:** (a) One camera tween shared with C44: follow k = 1 - exp(-9dt), a 0.5 s lookAt glide, a 140 ms cursor-anchored zoom. Markers and effects aged in real seconds; a banner queue; an odometer count; milestone petals; a 1-frame bite flash; ≤3 px cave-in shake; a reduceMotion setting. (b) Formicarium frames and a plaque (colony name, Day N) at low zoom, free until stamps exist; the Lab frame adds a mm ruler. (c) Frost creeps in from the corners when cold blocks foraging (12-30% reach, alpha ≤0.55).
- **Prerequisites:** C44 shared tween
- **Risks:** Pixel-art clash. Particle cap.
- **Key files:** `render/Camera.h`, `app/Game.cpp:152-185`, `render/Markers.cpp:31`, `render/Effects.cpp:18`, `render/Renderer.cpp:191-199`

### 62. Typed sim facts (C03)

*Typed facts on the outbox replace fragile story-text matching for feats, the guide, audio and the Director.*

- **Theme / tier:** Foundations & Fixes / foundation · **Effort:** S · **Impact:** medium
- **Why it matters:** High leverage at S. It also fixes the snapshot outbox-drop hazard.
- **Player decisions:** None.
- **Design:** SimEvent::Kind::Fact {fact, tick, n[4], key}, with postFact() also calling StoryKeeper::onFact. About 20 entries, added only when a consumer needs them: AntDied, QueenDied, BroodDied, Eclosed, ColonyPerished, CreatureArrived/Left/Killed, RaidStarted/Ended, ChamberStarted/Finished/Flooding, CaveIn, UpgradeBought, FlightLaunched, StarvingBegan/Ended, SeasonBegan, StormEnded. About 25 emit sites. Move outbox.clear() from finishLoad into load(). Migrate the CreatureTests text checks to facts. Build it alongside its first consumers (Episodes, feats).
- **Risks:** Fact sprawl.
- **Key files:** `sim/SimEvents.h:23-41`, `sim/Colony.cpp:226-262`, `sim/Creatures.cpp:113-165`, `io/SaveNative.cpp:622-626`, `app/Game.cpp:119-140`

### 63. Friendly front door, comfort options and UI bug pack (C48)

*Quit, save age, UI scale, a colour-safe palette, one key table, and the input bug pack.*

- **Theme / tier:** Clear Information & UI / later · **Effort:** M · **Impact:** low
- **Why it matters:** It removes friction everyone hits. Scout and Queen colours are near-identical today.
- **Player decisions:** None.
- **Design:** Front door (S): Quit and Settings on the menu; 'Day 34 · 412 ants · saved 3 min ago'; remember the last New-world form; defer pending_ one frame so a loading overlay renders (the build takes 65 ms, so no async); C13 odds pips. Comfort (S-M): uiScale 0.8-1.6; reduceFlash (cap 0.25); an Okabe-Ito palette (Digger #E69F00, Forager #009E73, Scout #56B4E9, Defender #D55E00, Soldier #CC79A7); notice duration; one Action table drives the keys, toolbar labels and Controls text. Ship the bug pack early (see bugs).
- **Prerequisites:** C13 ratings
- **Risks:** The tool-options row overflows at uiScale 1.6; wrap it.
- **Key files:** `ui/Menu.cpp:34-173`, `app/Settings.h`, `app/Game.cpp:106,369-405`, `sim/Ant.cpp:30-37`, `render/Lighting.cpp:219`

### 64. F12 stills, auto-polaroids and 9:16 reel frame (C52)

*Keepsakes and a vertical reel framing for people who share clips.*

- **Theme / tier:** Story, Camera & Atmosphere / later · **Effort:** L · **Impact:** low
- **Why it matters:** Light retention and a distinctive sharing hook.
- **Player decisions:** None.
- **Design:** (1) F12 still (S): readback on the main thread, PNG encode on a worker, saved to Pictures/AntColony with an optional plaque. (2) Auto-polaroids (M) on Episode Close with losses, first chambers, milestones, flights and nemesis kills: one frame at the subject with the UI nulled, 384×216, ≤1 per 20 s, ≤80 per colony; an Album grid in the Story tab. (3) Reel frame (M, F9): a 9:16 RenderTexture with plaque and captions in the safe area. Drop the clip recorder.
- **Prerequisites:** C27; C53 plaque
- **Risks:** Mouse remap in reel mode.
- **Key files:** `render/Screenshot.cpp:10-16`, `app/Game.cpp:499-508,637-640`, `render/Renderer.h:68`

## Bugs to fix regardless

- Nurse food leak: every nurse fetches when any larva is hungry, and leftovers are thrown away by foodDebt = max(0, foodDebt - portions). Nurses took 94% of the store food that vanished (AntBehavior.cpp:566-568, 583-596).
- Nest self-lock: F::DUMP needs spots ≤4 cells above the original mouth, and groundAir returns sealed mound pockets, so carriers can't dump. Nest.cpp:383 returns before newEntrance at :412, leaving 1 entrance and 7-10 chambers even at 800+ ants (Nav.cpp:141-160, World.cpp:40).
- Plants are killed by FOOD/CORPSE/WASTE lying on the stem cell (84% of plant deaths), so flora collapses to ≤20 by d20 (Plants.cpp:187-192).
- Founding start is unwinnable: Ant::reserve=40 is set but never read, and the royal chamber is unreachable for the lone queen (Colony.cpp:99-106, 443).
- Diggers and cleaners ignore the cold: the dig quota has no temperature gate, so 231 diggers and 112 cleaners froze against 1 forager (Colony.cpp:650, AntBehavior.cpp:750-756).
- Predators keep biting after the 'leaving' line: biteAnt still runs in the Leave state (Creatures.cpp:297-307).
- The mole kills the queen at 25% per tick regardless of her hp (Creatures.cpp:480), and the mole despawns silently (:492).
- Heat damage reads coldTol instead of droughtTol (AntBehavior.cpp:754).
- The raid tally is tagged Good whenever 1 raider died, never counts ants lost or brood stolen, and says '1 raiders' (Creatures.cpp:155-165).
- 'flew away' alates count as deaths (Colony.cpp:242). stats.foodIn counts cleaner re-deliveries, and stray food near granaries is re-tidied in an endless loop (AntBehavior.cpp:176-186, 233, 624-627).
- Food in tunnels outside chambers (300-450 cells) is invisible to foodUnits, so laying and starvation act as if the colony were poorer (Colony.cpp:297-307).
- Snowless-winter event rule is dead code: 'if (!rate) continue' runs before the 0.6× spring adjustment (Events.cpp:98 vs :103).
- The dry-spell counter is unbounded, so the plant drought ×0.4 is on in 97-100% of seasons (Weather.cpp:174-175, Plants.cpp:181).
- Weather Sense automation fights the player: plugTimer is never reset, a manual reopen re-plugs, and a manual plug auto-opens with a false 'storm has passed' (Colony.cpp:509-531).
- Entrance plugs are LOOSE and can slide down the shaft; Flag::PLUG is never read, and move() drops flags (Nest.cpp:497-511, Physics.cpp:84-104).
- Player-dug shafts are never registered as Entrances, so they get no dump spots and no Seal coverage (addEntrance only at Nest.cpp:110, 358).
- Raiders spawn inside the Leave despawn zone, so raids can fizzle off-screen (Events.cpp:222-226 vs Creatures.cpp:322).
- The spider threat check uses horizontal distance only (60 columns), so spiders kill foragers without ever triggering defenders (Creatures.cpp:190-193, 295).
- The queen homes via the generic F::NEST and can strand in a nursery; queenChamberId is saved but never read (AntBehavior.cpp:663-669, Nest.h:99).
- The spring water-table rise (18 cells) exceeds the planner margins (14/12), and it applies in snowless biomes too (Sim.cpp:126-129, Nest.cpp:185, 243).
- Slow-on-events drops to 2× and never restores, and fires on announcements hours before contact (Hud.cpp:110-113).
- Markers and effects age per frame (2.9 s at 144 Hz) and the follow lerp is per-frame (Markers.cpp:31, Effects.cpp:18, Game.cpp:166).
- Opening the menu forces the live colony to run at 1× even when paused (Game.cpp:106).
- A dead colony keeps autosaving over the last living save; one slot; rotate-before-write; Continue ignores .prev (Game.cpp:328-332, SaveWorker.cpp:26-58).
- No confirmation before Generate, Import or New world: a misclick loses the colony within about 4 minutes (Menu.cpp:143-162, Panel.cpp:539-552).
- finishLoad clears the outbox, so autosaves and snapshots silently drop undrained events (SaveNative.cpp:622-626).
- Tunnel strokes are sampled once per frame with no interpolation, leaving gaps that silently break plans (Game.cpp:632-635).
- Dead code: the 'Below the water table' tooltip line (Hud.cpp:648); speedCap is saved but never enforced; Physics::step is unused; perm/erode entries are never read.
- Manage chamber click sets the camera directly, and follow drags it back (Panel.cpp:437-442). Banners overwrite each other with no queue (Hud.cpp:89-94).
- Panel priority and soldier sliders bypass cmd:: (Panel.cpp:400-403).
- Brood deaths are silent (killBrood never reaches the story; 124 crushed in one run); the winter starvation text says foragers can't bring enough food (Colony.cpp:226-233, Story.cpp:240).
- Story text: 'a apple tree' (Events.cpp:197-200); the spider spawn says 'near the colony' at the world edge (Events.cpp:207); worms 'dried out in the sun' after lightning or at night (Creatures.cpp:133-138); heatstroke uses the generic icon (Story.cpp:209-216).
- Upgrade descriptions mislead: Flood Instinct promises evacuation that already happens by default (Colony.cpp:32, 466-467); Dry Granary is world-wide rather than per-granary (Physics.cpp:228); tall grass adds aphid honey but drops never land on it (Colony.cpp:489-505); disabled Buy buttons stay clickable with a vague message (Panel.cpp:490-492).
- Recruitment ignores spot strength: foragers pick a food spot uniformly (AntBehavior.cpp:468-470).
- Input: Space key repeat toggles pause repeatedly; Esc opens the menu instead of closing the panel; Scout #f4d84a and Queen #f2c94c role colours are near-identical (Ant.cpp:31-35).
- Large-caste queen sprites are clipped by the raster window; the rain drop cap discards the oldest (lowest) drops so rain vanishes mid-air.
- JSON positional arrays are read with unchecked operator[], so a truncated save is undefined behaviour instead of a readable error (SaveNative.cpp:516-521, 583-591).
- Game::advance silently drops the tick backlog: 800+ ant colonies cannot reach 32× and nothing says so (Game.cpp:113-114).
- core.rng_derived_helpers fails on glibc: std::log differs by 1 ulp, which affects Rng::expo (portable log needed for CI, share codes and dailies).

## Gaps the judges found (and where they went)

- Royal chamber choice and moving the queen: added as N1 (cmd::setRoyalChamber; queenChamberId becomes authoritative and the F::NEST homing bug is fixed).
- Player-placed entrances and registration of dug shafts: added as N2. The automatic entrance gate fix stays in C01.
- Queenless zombie state with no single owner: N3 owns the Orphaned flag and end card; C34 owns succession and egg-eating; C43's farewell and C51's defeat reuse the flag.
- 'Same world, try again' retry loop: folded into N3 so it ships before Trials, rewind or the fate stream.
- Upgrade economy rework (exact effects, purchase guard, Royal Brood price, per-species prices, cozy auto-invest): added as N4.
- Food freshness by type: added as N5 (moist-byte age counter; insects rot, seeds and honey keep).
- Performance headroom (ant column bins, bench.colony_1500, honest speed chip): added as N6, a prerequisite for C20 phase 2, C37, C39 and C46.
- Small crisis verbs (forage leash, planner wish chips, dig them out, brood chase): bundled as N7.
- Sim-side season/year hook and Season Report, plus gentle cozy goals (next-milestone bar, care card): added as N8.
- Living-plant vigour and growth model: added as N9, an explicit prerequisite for C32, C21 phase 2, C49, C50 and C55.
- HUD layout budget and Keeper's Book overlay: added as N10, built before the cards multiply.
- Run config not persisted (load rebuilds SimOptions from seed, biome and species only): folded into C04 as a shared run-config block for pacts, modes, trials, heritage and rival tier.
- Food ledger telemetry: C06 owns transient daily counters, C24 owns the 40-day ledger, and the foodIn cleaner fix is in C01.
- Labour is never scarce (55-80% idle): treated as a design rule. Every verb's cost is exposure, food or time; C15 makes Rest an explicit reserve; C09 cluster metabolism is the one labour-linked upkeep. No labour sink is added yet; revisit after C01, as bigger colonies may change idle share.
- Early-game decisions in the empty first 9-11 days: N4's species price table gives openings, C28 adds an inciting incident by day 2-3, N7's leash and C10 founding add choices, and C44 and C46 handle pacing.
- Snow-biome winters with nothing to do: covered by C09 Hunker depth and wake timing, C16 winter nursery, N1 moving the queen, C32 root herds, C22 inside drops and heat mat, and C46 skip-ahead. No dedicated winter project yet.
- Late-game goals for plateaued 800-ant colonies: C30 City and Metropolis ranks, C28 Great Events, C11 flights and lineage, C36 outposts, and C20 rivals.
- Cross-platform determinism (portable log): folded into C05 part 4 for CI, share codes and dailies.
- Brood recycling had three owners: the automatic famine buffer is in C01, and C34's 'Eat the eggs' order reuses the same helper.
- The snowless-winter dead-code bug was moved from C28 into C01.
- Wall-clock/frame-rate bug pack and story-text polish: listed under bugs_found as fix-regardless items.
- Creature intent tags and plain-language predator rules: folded into C07 telegraphs (cheap S).
- Embodied control (guide a single forager): noted but not ranked. It has no code-verified design; C14 marks are the nearest substitute.

## Deliberately dropped or deferred

- C17 Colony's Calls was merged into C07 as the dilemma answer layer (turning points only, defaults equal the AI). A daily council would be pop-up spam.
- C06's Feast/Lean/Famine ration tiers were dropped: egg control belongs to C09 stances, and 'nurses eat eggs' would be a free food fountain because laying costs nothing.
- C16's brood-ladder physics was excluded: it adds 2 nav fields (shifting every schedule) and on its own is a nerf.
- C08's alarm pheromone, brood evacuation and army-ant swarm were deferred: a new nav field forces a re-bless, and 300 creatures blow up antsBite cost.
- C14's separate Windfall registry and Task::Escort were dropped; Claim is a shortcut that places Trail plus Rally marks.
- C15's work orders and torpor upkeep were dropped: idle ants become a reserve that other verbs spend.
- C30's exclusive doctrine tree was deferred until rivals and outposts provide capstones.
- C18's Instinct-point tree was replaced by two-card lessons, to avoid a third currency.
- C31's continuous ant size and the protein/sugar economy were deferred: stores are ~100% insects today; brood recycling moved into C01.
- C35's mid-run hand-over to an heir colony with ruins was dropped: XL, because everything assumes one Colony.
- C51's Yard campaign (multi-Sim patches) was dropped.
- C54 Instant Replay was deferred (XL); its foundations pay off first through C26 rewinds.
- C52's in-game clip recorder was dropped (OBS or Win+Alt+R already record the reel frame).
- C47's generative Colony Song was deferred; population voices are noise.
- C04's 'v3 named sections' rewrite was dropped: the meta is already lenient JSON.
- C48's async world generation (the build takes 65 ms) and its cross-section preview were dropped.
- C45's per-forager spores and pairwise proximity infection were dropped: grooming would always cancel them.
- C40's off-map lair, reveal and Avoid zone were dropped: an empty lair is a promise with no mechanic.
- C46's real-time offline catch-up was dropped: it clashes with challenge pacts.
- C49's butterfly pollination (an invisible ×1.3) and myrmecochory were cut.
- C29's six-chapter campaign was deferred until the C19 Trials engine exists.
- C25's lantern was dropped, and its aphid and sentinel cosmetics moved to C53.
- C21's rival doctrines wait for the Rivals theme.
- Embodied control ('lead a forager', SimAnt-style) has no verified design yet; C14 trail marks are the nearest substitute.

## Judges' top-5 picks

- **Gameplay & player agency (owner's #1 priority)** — Build in this order:
1. C01 'fair winter' fix pass, with C02's S-size command routing as a rider. Without it no player policy beats the default AI, so every later lever would be noise.
2. C06 Winter Ledger plus reserve line. It is the first economy lever and the information the rest depends on; C12, C09 and C07 reuse its runway and forecast.
3. C08 Recall/Seal/Muster with ETA chips. These are the threat-response verbs: M effort, three distinct costs, answering the most frequent events in warning windows that already exist.
4. C07 alert tray and speed governor, which also absorbs C17's answer buttons. It gives players time to act on C06 and C08 at 16-32x instead of 1.2 s.
5. C12 Hard Season Brief and Verdict. It turns the loop into a yearly goal and grade, so autumn becomes a growth-versus-stockpile bet with honest numbers.

Together these make one loop: read the threat or the forecast, pick a costly response, see a graded result.

Next, in order:
- C09 Stances/Hunker, the big seasonal dial.
- C14 Scent marks and Claim, frequent spatial agency.
- C34 Brink, failure that offers choices.
- C32 Aphid pastures, once plants survive.
- **Three-player panel (cozy watcher, challenge-seeker, strategy fan). The code-verified verdicts take precedence over the raw candidates. Scores weigh delight for at least one persona without annoying the others, fit with the layered cozy+challenge+strategy blend, and the brief's priority order. Hard dependencies and XL chains lower a score a little. C17 was merged into C07 and is scored 0.** — 1) C01 'fair winter' fix pass, with the cheap C02 and C05 plumbing riding along. The playtest shows winter, founding and nest growth are decided by leaks, so nothing else is testable or fair until this lands, and retuning needs replicates plus the fate stream. 2) C06 Winter Ledger and reserve line. It turns the number-one killer into a visible target ('need ~700, have 312') with a real growth-versus-stores bet, and Auto mode covers cozy players. 3) C08 Recall/Seal/Muster shipped together with C07's alert tray and speed governor (C17's dilemmas folded in). Warnings get answers, 32x becomes playable, and per-type notify, slow or pause keeps watchers un-nagged. Build C44's small Watch Mode slice on the same governor if there is room. 4) C13 Pacts and honest odds: the explicit layering dial. Cozy removes instakills and is generous, Wild adds hardships that change your plan for score, and the first world is gentle. 5) C12 Hard Season Brief and Verdict. It gives each year an act structure and star grades, reusing C06's estimator, so challenge players get a test and strategists get a deadline. Together these five create the core loop: read the season, bet in autumn, answer crises, survive the test, at whatever difficulty each player picks. Next wave: C44 Watch Mode (the cozy headline), C26 confirm and dawn rewind with run modes, C34 Brink and succession, C09 stances and overwintering, C11 flight finale, C32 aphid pastures.
- **Lead engineer** — Build order:

(0) Plumbing sprint, small but done first: C05 parts 1, 2 and 4 (the --bless tool, committing the scratch headless harness as tools/headless with CI, and the gameplay regression tests), plus the fate stream, together with C02 (S). Without the harness, the C01 retune is single-seed guesswork, because commands reshuffle the weather.

(1) C01, the fair-winter fix pass, validated with 36 replicates. Every later decision is noise until the nurse leak, dump self-lock, cold diggers and instakills are gone. Add C31's brood recycling and C28's snowless-winter rule as extra items.

(2) C06, Winter Ledger, runway and reserve line. It makes the number-one killer legible and turns winter into a goal, and its runway and upkeep functions are reused by C07, C12, C24 and C34.

(3) C08, Recall/Seal/Muster. These are the first real mid-crisis verbs, at M, opt-in, with the plug-automation bug fixed and Seal made temporary. Add player-dug entrance registration.

(4) C07, the alert tray and SpeedGovernor. App-side and risk-free, it gives the player time to use the C08 verbs at 32x and becomes the home for C17's dilemmas.

(5) C12, The Hard Season Brief and Verdict. It is the first goal structure, built on C06's forecast, and is fingerprint-safe.

C15 (S, presentation only) rides along wherever there is slack. Next in line: C13 (the cozy/challenge dial, tuned after C01), C27 then C34 (crises with honest endings, and the end of zombie colonies), C26 phase 1 merged with C04's slots, and C20 phase 1.

Rationale: items 1-5 are each about M, all but C01 leave default behaviour alone, and together they create the core loop of forecast, warn, answer and grade. They also land the shared pieces (cmd log, runway model, SpeedGovernor, fate stream, harness) that most later candidates assume.

## Method

1. Six readers mapped every subsystem (colony/AI, world/physics, wildlife/story, UI, rendering, tech/saves); the web prototype was ignored as requested.
2. A headless Linux build of the simulation (38/39 tests pass; the one failure is a glibc `log` 1-ulp difference) ran ~75 long colonies with a custom driver.
3. Seven designer lenses (core loop & agency, strategy, challenge & goals, cozy progression, living biology, story & watchability, polish/UX/audio) wrote 105 ideas.
4. Ideas were merged into 55 candidates (none silently dropped), then nine skeptical verifiers checked each against the source code — refuting premises, finding integration points, re-estimating effort and rewriting designs.
5. Three judges (agency, player joy across cozy/challenge/strategy players, build value) scored everything; a synthesizer ranked, tiered, bundled and added gap items.
