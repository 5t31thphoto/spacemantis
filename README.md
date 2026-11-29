# SpaceMantis

**Roguelike space-career game for M5Stack Core2.**

SpaceMantis is an Elite-like game with the spreadsheet hidden underneath the flight view. There is no galaxy map, no plotted course, no hardpoint screen, and no inventory Tetris. The player flies into things and makes opportunistic decisions.

> **See what is here → commit by flying or one verb → dive or deal → progress ticks → die lost but not erased → until depth is the real map.**

**One firmware, three worlds.** Space is home. A terrestrial world can be walked (the surface is MantisPlanet: fish, jar bugs, scan creatures); an ocean world can be dived (the depths are Seadiver). All three run on one engine (`src/core`) and hand off to each other through a director (`src/main.cpp`): PROBE a world from orbit, fly on in, beam down, explore, call the ship, and you're back in orbit with what you found.

## The rules

- **No course plotting.** Navigation is semantic gates plus subspace depth.
- **No ship-management minigame.** Earned capability is automatically equipped.
- **No quest log.** A station or encounter offers a small local hand of work; accepting it creates one active lead.
- **No galaxy map.** The player knows only what has recently been heard, what gates are visible, and what deep landmarks have become meaningful.
- **Dive, don't jump.** Flying into a named gate is the choice of destination. It spawns the next gate, and the third is a portal. Each portal moves exactly one layer. Resurfacing is a dangerous shortcut.
- **Real space pays experience; the deep pays money.** Nobody keeps coordinates in real space. Subspace connects every point of it, and the deeper you go the more compressed and connected space becomes. A way through the deep is the most valuable thing a pilot can carry.
- **Lost in space is literal.** Destruction reseeds the universe and wipes surface/shallow place knowledge while the pilot, career and fitted capabilities survive. **In fiction the pilot only knows they are lost** — theories about the deep, bad jumps, charts that lie. They never learn that their previous cosmos is gone.
- **The deep becomes smaller.** Deep layers contain a rising fraction of unique and persistent places. Some are authored signatures; others are procedural places that acquire persistence when discovered.

## Flight

### Controls

- **Tilt:** aim the nose, relative to a captured neutral flight pose.
- **Slide:** yaw (left/right) and roll (up/down), quick and precise. It never drags the sky.
- **Throttle:** the slider on the right edge. Drag it; there is a soft detent at cruise. Low is all stop, high is boost.
- **Tap:** target anything in space. Its verbs appear beside it.
- **A:** next target. **B:** re-center the tilt pose. **C:** snap the throttle to cruise.
- **Hold C:** the status screen: a Liminar Transit pilot license (records the escape pod keeps: bank, ranks, fixed points) over a diagnostic of this hull (lost with it: condition, hold, fitted systems, depth rating). A visual reference only; any tap or button closes it, and the world waits.
- **Hold C again (on the status screen):** the pilot journal and your active lead. Hold C again for the license.
- **Hold A:** the map, the pilot's memory of subspace lanes drawn as *the deep is small* (real space outside, the Deep Cove at the centre). Places you have been sit on the rim in network order; gates you have seen hang outside them; rumors are tethered to where you heard them; fixed points sit on their rings. Tap a place to trace the remembered way from here. Hold A again for *this system*: star, bodies, dock, every gate here and who built it, or in the deep what the scanner picks up. Visual reference only.
- **Quick taps** of A, B and C act on release, so a hold never also does the tap.
- **Reticle / alignment:** light assistance exists only when nearly threading a gate or portal: a nudge, not an autopilot.
- **Gate threading:** a gate only counts when the ship actually passes through the ring. Missing one does not select it: the ring stays where it is, so come round and fly it again.

### A trip

1. In real space a few named gates fan out around you. Each shows a place and its **depth**: how deep a dive the way there takes. Names come from rumors, the job you took, places you have been, charted deep landmarks, and places nobody has heard of. A depth marked `!` is past what your hull is rated for.
2. Fly into one. That is the whole decision. The next gate appears ahead, then a **portal** whose inside already shows the next layer.
3. Every portal is one layer down, until the destination's depth. Then the chain turns and every portal is one layer up.
4. You resurface **at the place**, far across the universe. A way through depth 2 or more pays real money on arrival; depth 1 is everyday infrastructure.

Pushing past your depth rating risks a glitch at the portal. A portal that cannot take a dry tank turns the chain back up, and you surface somewhere else. A dry climb costs hull, so nobody is stranded below.

### Travel layers

| Layer | Feel | Who is there |
|---|---|---|
| Real space | restrained stars, dusty nebulae, a local sun, lit worlds and giants | travelers, merchants, security, pirates, stations, asteroids, pods, wrecks |
| The Shallows | dark teal distortion, stars begin to smear | lost travelers, sub-pirates in the liminal wake, anomalies |
| Smuggler Roads | marbled violet, streamers flowing past | sub-pirates, deep traders, wrecks, first landmarks |
| Below the Roads | the sky folds into a kaleidoscope; collapsed stars bend light | hostiles, anomalies, landmarks, afterimages |
| Deep Cove | a tunnel folded into itself, a heartbeat that inverts the sky | the ghost fleet; the whole layer is persistent |

The deep is smaller: gates come closer together the further down you are. The Deep Cove keeps the same local gate names, light and places in every universe. Real-space people barely believe in sub-pirates, never mind the cove.

## Context verbs

Tap a thing and it offers what it can do, given what it is, what your ship can do, and what is going on. There is no menu. Green is talk, red is violence, blue is dock:

| Target | Verbs |
|---|---|
| Ship | HAIL / ATTACK (the deep hostile answers to SIGNAL) |
| Station | DOCK — the docking computer flies you round to the slot |
| Asteroid | MINE (SPENT, HOLD FULL when it can't) |
| Gas giant | SCOOP near the cloud tops (TANK FULL, SETTLING) |
| Escape pod | RESCUE |
| Wreck | SALVAGE / ATTACK |
| Artifact | READ / ATTACK |
| Anomaly | SCAN / ATTACK |
| Deep landmark | CHART |

A verb out of range shows its distance instead. Aggressive contacts don't wait: pirates bend toward you and open fire when close. A good cloak and Ghost rank help you slip them, and boosting away works too.

### HAIL — green

Parley, trade, bluff, request help, rescue, receive rumors, read anomalies.

### ATTACK — red

Combat is a short resolve, not a dogfight simulator. Weapons, shields, career ranks, depth and encounter type alter the result.

### DOCK — blue

Aim for the blue gate in front of the slot, or tap DOCK. The board is thin: refuel/repair and sell/buy are business, and you stay docked. Taking work, buying a rumor or taking the board's opportunity **sets your course**: you are taxied out with that destination's gate waiting right in front of you.

## Worlds you can go down to

Some systems have a **world** beside (or instead of) the gas giant: a terrestrial world or an ocean world. Each is made from its seed by a **recipe** (`src/core/recipe.cpp`), the same world every time you come back until the universe is wiped. The recipe colours the sphere you see from orbit exactly as the ground will be: its leaves, grass, rock, water, sky and sun, its creatures and flowers, which biomes its land leans toward, its climate (lakes, snow, sand, mist, glowing moss), how fast its day turns and how high its sun climbs.

Terrestrial: Verdant, Amethyst Jungle, Rust Desert, Glacial, Crimson Forest, Gloaming (endless dusk, the forest glows), Golden Savanna, Ash World, Coral Bloom, Azure. Oceans: Tropical, Abyssal, Frozen, Violet Sea, Emerald Sea, Rose Sea.

- **PROBE.** Fly toward a world and it locks on; tap PROBE. A toast names it ("A ROSE SEA") with what it's like and how much lives there. The first probe of a world logs it in the pilot's **logbook** and pays exploration data.
- **EXCURSION.** Keep flying in (closer than about 0.7 of its radius above the surface) and the verb becomes EXCURSION: the ship turns to the world and takes you all the way down.
- **Or fly it yourself.** A world you can land on doesn't fight you: fly lower and lower until the surface is right there, and you're down.
- **The beam-down.** The camera pulls back to your ship skimming low over the curve of the world; the teal transporter beam takes you down, crackling with green plasma, and the camera tips down it and rides it with you: inside the light, the sky thickening and the clouds rushing up past, until the ground comes up white and the world is around you. On an ocean world the sub (the user's art) drops away from the ship on a plum beam (#5D005D and brighter) full of teal (#007373) sparkles, and rides that down. Coming back up is the same ride the other way, out of the sky and into the stars.
- **On a planet** (MantisPlanet's controls): walk, fish, jar bugs. **Tap a creature to scan it**: the brackets close on it while it's read; every world names its own species. **Hold A** to call the ship: it comes down out of the sky (whichever ship you're flying), and the teal beam takes you back up. (Tap A is still the screenshot.)
- **A compass.** The astronaut's kit (MantisPlanet's wanderer had only the sun, the moss and the North Star): a thin heading tape along the top edge, N / E / S / W riding it as you turn.
- **In an ocean** (Seadiver's controls): dive, scan what lives there. **Hold A** for the chart and tap **RECALL SUB**: the plum beam comes down through the water and takes you home.
- **The cockpit view** (the sub; ships' cockpits to come). **Hold B** to switch between the classic view and the cockpit (as in the other games; the choice is remembered). The floodlights moved to a **double tap** on the screen (a single tap still scans). You see the sea through the canopy, the floor panels under the dash glass too, and the dash is live: the sonar (heading up: what's swimming near you, the ping going out), depth and the floor below, knots and the throttle, the floodlights and scanner lamps, your heading on the stalk monitor, and nine dials (speed, throttle, depth, the floor, pitch, turn, pressure, the water's warmth, the light). The throttle slider rides the right-hand frame. The art is the user's (`tools/art/sub.py` turns it into `src/sea/cockpit_art.h`; the white slots in the HUD version of the art become the instruments' places).
- **Back in orbit**, high above the world, nose down so it fills the bottom of the glass, throttle back at cruise (hands off, you skim past it rather than straight back in). Specimens ride in the hold; the data is already safe in the logbook.

Everything logged pays: a probed world, a creature scanned, a fish landed, a bug jarred (more for a species that world has never shown you). The logbook rides in the escape pod with the license: **exploration data is never lost**. Sell it at any station or outpost board (SELL HAUL + DATA). Hold C on the license for the journal, and again for the **worlds log**: every world probed, its type, its life, how many species you logged there.

## The money

- Real-space exploring (unheard-of places, hails, rescues) mostly pays **experience**.
- A way through **depth 2+** pays on arrival: roughly 90 / 280 / 700 credits for depth 2 / 3 / 4, half again for a place nobody had heard of.
- **Charting** a deep landmark for the first time pays 70 × depth²: up to about 1,100 credits for the deepest.
- The **ghost fleet** in the Deep Cove trades in fixed points, not goods. They ignore pilots who still count stars.
- **Exploration data** (probes, scans, catches) sells at any board, and pays Wanderer experience. It survives the loss of the ship.
- **Specimens**: alien fish and insects brought back up ride in the hold and sell at any station; the deep outposts pay more for the strange.

## Sound and haptics

Space has a voice now, on the same synth as the worlds below (`src/space/sound.cpp`): the drive rising with speed, each layer of subspace its own breathing chord, a throb near heavy bodies, a tearing sweep at portals, a voice for every verb (fire, hits, booms, hails, gates, docking, the probe's ping, the transporter), and the shared score: a long steady flight builds a passage; a fight or a dock hushes it. Long-press the screen anywhere to mute; the setting is shared by all three worlds.

The Core2's vibration motor is the low end. Layers hum and throb: a tidal pulse near heavy bodies, a tearing hum that builds as a portal approaches, the pressure of subspace, a heartbeat below the roads. One-shots pop and thud: weapon fire, hits, the thread of a gate, the purr of docking. On a portal crossing the hum peaks, then cuts to total silence.

## Hidden spreadsheet

The firmware tracks:

- eight career tracks and rank/XP
- weapon, shield, mining, scanner, trailer, stabilizer, bulkhead and cloak capabilities
- fuel, hull and hold bulk
- local market weather and commodity volatility
- security/pirate/house/under pressure
- rumors and known gates with local expiry
- emergent story flags
- universe seed
- depth/glitch tolerance
- persistent deep landmarks
- procedural encounter weighting
- opportunistic contracts and their consequences

The UI exposes consequences, not the table.

## Careers

- **Hauler** — cargo capacity and supply work
- **Gun Hand** — weapons and bounty pressure
- **Prospector** — mining yield and landmark extraction
- **Rescuer** — survival and escort/rescue opportunities
- **Trader** — market access, fuel economy and commerce
- **Wanderer** — unknown gates, scanner quality and discovery
- **Depth Runner** — bulkheads, deep survival and persistent landmarks
- **Ghost** — cloak, security pressure and quiet work

Ranks quietly modify capabilities and the kinds of encounters/offers the universe supplies.

## Persistence

A destruction is a universe wipe, not career permadeath.

**Retained:**

- career ranks and XP
- earned capabilities
- credits
- persistent story flags
- discovered deep landmarks

**Wiped:**

- rumors
- known surface/shallow gates
- regular routes
- current haul
- local heat

A deep landmark is not truly persistent merely because it exists in the procedural table. The pilot has to **chart it**; charting writes a persistent flag with the life it was charted in. Charted landmarks appear as destination gates in any later universe. The first time a pilot charts a place they already charted **in a previous life**, the game shows its one ending card, THE DEEP IS SMALL, and then they keep flying.

## Content model

SpaceMantis uses compact card-sized content rather than dialogue trees. Procedural names, encounter flavor, station opportunities and deep story beats are combined with flags and depth bands to create emergent continuity.

The game is deliberately capable of producing lines such as:

- a traveler asking whether you know the way back
- a merchant selling a place-name
- a patrol caring more about your gate label than your cargo
- a sub-pirate noticing your resurfacing wake
- a scanner revealing an impossible geometry
- a deep landmark whose name survives a later universe wipe

These are consequences and clues, not a quest log.

## Current content families

The current encounter deck includes travelers, merchants, security, surface pirates, sub-pirates, hostile deep contacts, anomalies, asteroids, gas giants, stations/outposts, escape pods, wrecks, deep artifacts and the ghost fleet. Everything uses the same interaction language: tap it, choose the verb it offers, resolve, keep flying.

The station board includes haul, bounty, rescue, survey, smuggle, tourism, outpost supply, escort and market work, plus ghost runs, depth runs and landmark watches from the opportunity board. Work only becomes active when the player commits to it; merely looking at an offer has no cargo side effect.

## Repository / deployment

The project keeps the supplied Mantis GitHub/PlatformIO structure and the supplied Pages workflow. The workflow consumes a root project ZIP when present, replaces `src/` as a payload, builds `m5stack-core2`, stages the merged firmware, and deploys the web flasher to GitHub Pages.

The workflow directory is intentionally preserved exactly as supplied by the project template.

### Source layout

```text
src/main.cpp      the director: one world at a time, the handoffs between them
src/core/         the engine every world shares
    frame, display   the 160x120 indexed frame and the core-0 LCD streaming pipeline (+ the overlay)
    audio, music     the synth host (master bus, events, speaker task) and the conductor every world cues
    dsp              oscillators, filters, reverb, tape echo
    haptics          one motor engine (layers, one-shots, gestures, taps); each world adds its vocabulary
    input            the tilt stick, the touch pad, the throttle slider (the ship and the sub share them)
    route            the biome route planner (segments, heading streaks, specials, blending)
    noise            hashes, value noise, the sky clock
    recipe           world recipes: what kind of world a seed makes, and how it looks
    logbook          exploration that survives anything: worlds, species, unsold data
    world            the ticket down and the haul back; the hardware boot
    font, mem, card, settings
src/space/        SpaceMantis (worlds.inc: probe, excursion, the beam-down, the return)
src/planet/       MantisPlanet (visit.inc: the scanner, the haul, calling the ship)
src/sea/          Seadiver (visit.inc: scans to the logbook, RECALL SUB)
```

The two worlds below take everything they build when you arrive and give all of it back when you leave (`core::worldAlloc` for buffers, `core::worldTake` / `worldNew` for the many small things like creature sprites): back in space the heap is exactly where it was at boot, however many worlds you have visited, and `tools/host/game/memprobe.sh` fails the build if a trip leaves anything behind. Static RAM (.data + .bss) is ~57 KB for the whole game, less than MantisPlanet's alone.

| where you are | internal RAM (heap) | PSRAM (heap) |
| --- | --- | --- |
| space | 116 KB | 4 KB (+ the 150 KB canvas) |
| on a planet | 226 KB | 127 KB (+ the 150 KB overlay) |
| in an ocean | 223 KB | 37 KB (+ the overlay) |

### The flash footprint (and how to shrink it later)

Measured on the workflow build: 1,833,829 bytes (28% of the 6.25 MB app slot), against 1,252,429 for SpaceMantis before the merge; the +581 KB is all of MantisPlanet and Seadiver (as three separate apps they'd be ~3.2 MB). Roughly: Arduino + M5Unified + M5GFX ~0.65 MB, the Wi-Fi/ESP-NOW driver ~0.45 MB, our code and art ~0.7 MB. Ways to cut it without losing anything, most certain first (get `.pio/build/m5stack-core2/firmware.map` first, to turn the estimates into numbers):

1. **Lossless art compression: done** (-101 KB). The older raw art (the Mantis ship, the portrait and pod icons, the pilot helmet, the logos, the equipment table, the four other ships, the bug jar) is packed by `tools/art/pack.py`: run-length coded, through a palette where an image has 256 colours or fewer, 197 KB down to 94 KB. `core/artpack` unpacks each into PSRAM the first time it's drawn, where it stays (about 197 KB of PSRAM if every one is seen). The raw headers live in `tools/art/raw/` and are the source for these images: edit or regenerate there, then re-run the packer. `tools/host/art/artpack_test.sh` (in `run_all.sh`) checks that every image unpacks to its original bytes. (The newer art was run-length coded from the start: the partner, the sub, the cockpit.)
2. **-Os for cold code, -O2 kept for hot loops** (-100 to -180 KB). The build is -O2 everywhere (inherited from MantisPlanet/Seadiver; SpaceMantis was -Os). Menus, boards, saves and lore don't need speed; the renderers, the audio and the display stream do (per-file or per-function `optimize("O2")`). Add `-fno-exceptions` (nothing throws). Needs a frame-rate check on the device.
3. **Fold repetitive code** (-30 to -60 KB). Space's hand-drawn panels and boards into table-driven widgets; the sea's per-prop drawing code into data. The pixel baselines prove nothing changed.
4. **Trim the libraries** (-50 to -200 KB, unknown until measured). M5GFX's board autodetect likely links every M5 device's panel and touch drivers (a Core2-only configuration); ESP-NOW may drag in WPA crypto it doesn't use.
5. **Plain ESP-IDF instead of Arduino** (another -200 to -400 KB; a real port): Bluetooth fully out, a lean printf, every component built small; `millis`, Preferences, SD and SPI behind a thin layer in `core`.

Moving the art to the SD card would shrink the binary too, but it makes the game depend on the card: not done.

### Host tools

`tools/host/` compiles the real `src/` against small desktop stubs. It needs only `g++` (and Python + Pillow for the PNG renders).

```text
tools/host/run_all.sh [quick]   # everything below
tools/host/devcheck.sh          # every source down its device path (HOST undefined), syntax only
tools/host/game/run.sh          # the whole firmware: space -> planet -> space -> same world -> sea -> space
tools/host/game/memprobe.sh     # the heap world by world, and a leak guard over many trips
tools/host/game/duoland.sh      # two copies of the game in one shared sky (signals): landing from it, the surface duo and the ocean duo (DUO_FILM=1: frames)
tools/art/partner.py            # the mantis astronaut sheets -> src/planet/partner_art.h (key, cut, palette, RLE)
tools/art/sub.py                # the sub (five views) and its cockpit -> src/core/sub_art.h, src/sea/cockpit_art.h
tools/host/game/film.sh [ocean] # every frame of a trip down by hand and back up, to an MP4
tools/host/space/run.sh         # soak: a bot pilot flies 6 seeds x 2 simulated hours
tools/host/space/worldsnap.cpp  # frames of the world flow: approach, probe, excursion, beam-down, return, records
tools/host/planet/run.sh        # MantisPlanet's suite, incl. 59 golden frames (pixel-identical to the reference)
tools/host/sea/run.sh           # Seadiver's suite and soak
```

The soak fails on a stuck trip, a theater that never resolves, NaN positions, broken sheet ranges, or non-ASCII text reaching the display font. `docksweep.cpp` tests the docking computer from random approaches. `snap.cpp` + `render.py` render scripted frames of every state to PNG for a look check. `tests.sh` runs the focused tests: job completion, lanes and the atlas, saves across power cycles, and the deep encounters.

### Local build

```text
pio run -e m5stack-core2
```

### Web flasher

The Pages site contains the generated merged firmware and an `esp-web-tools` installer for compatible browsers.

## Places keep their lanes

Arriving somewhere for the first time deals it its own gates: mostly to places nobody has heard of, sometimes back to a name you have only seen. After that a place keeps the same lanes (and the same dock, or lack of one) until the escape pod launches. The place you came from always offers the gate back. A rumor opens a new lane from wherever you heard it. The map shows exactly this memory, and wipes with it; charted fixed points survive.

## Saving

With an SD card in the Core2, the game keeps `/spacemantis-saves/pilot.sav` (the whole game, including where you are and how far into a dive), a readable `journal.txt`, and a `README.txt`. It saves on meaningful events and every half minute, and on power-up picks up where you left it. Internal flash keeps a mirror, so no card means nothing is lost.

- **New game:** hold **C** (alone) on the title screen for three seconds. The bar turns red just before the save is cleared. Or delete `pilot.sav` (only that file) from the card.

## Below the roads

Something lives down there. It is rare, and it never hurts the ship.

## Signals (experimental)

Hold **A + C** on the title screen for two seconds to switch Signals on (again to switch it off). Docks then show a **SIGNAL** button.

Two pilots on two Core2s, near each other: both dock, open SIGNAL and **commission a portal**. Pairing needs no caller or answerer: both beacon, each pairs with the first other commissioning device it hears, and roles come from MAC order (the lower MAC is the *anchor*: it seeds the sky and owns the shared contacts). When both see each other, **OPEN GATE** turns green and launches you toward a magenta gate. One layer down there is an experimental wake; climbing out, something goes a little haywire, and you are in the same sky as the other pilot.

- Target the other ship: **HAIL** opens a chat window (presets and a keyboard); **TAG** fires a harmless volley that only lands if you are on them. Get tagged and you are it.
- The anchor's contacts (pirates, merchants, pods) appear in both skies; shooting down a shared pirate counts for both pilots' work. The meeting sky's dock posts **PIRATE NEST (CO-OP)**.
- The shared sky has a **world** in it, the same world for both of you (the session seeds it, nothing from either pilot's own universe). Either of you can go down to it, or both. While you're down, the link stays up: the other pilot sees your ship parked low over the world with its beam down to the ground ("MANTIS-3456 BEAMED DOWN TO ..."). If the anchor goes down, the guest flies the shared ships until it's back, so the sky doesn't freeze. You come back up into the same session.
- **Down there together** (the surface duo, `src/planet/duo.inc`). Every device dreams its own world as its pilot walks, so two pilots share one dream: whoever was down first *leads* (a tie goes to the anchor); the other lands beside them, and while they're within about 10 m the follower's device mirrors the leader's dream: the same trees and stones, the same creatures, the same distance walked (the same biomes), the same clock and sky. Each sees it from where they stand; you see each other (the mantis astronaut, front, back or side, walking or standing, lit by the world's light and hidden behind whatever's nearer). Drift apart and the dreams part: the other pilot fades to a flickering ghost and then only the **compass** knows where they are (a diamond with the metres to them; an arrow at the end of the tape when they're behind you). Walk back and the dreams cohere again.
  - **Tap their card**: a wave. **Tap the compass**: "come over here" (an arrow flashes their way on their screen).
  - **Scan a creature they've scanned too**: it's **CONFIRMED**, a 40cr bonus for each of you, and the logbook keeps the credit: who found it, who confirmed it (the worlds log lists them under WITH OTHER PILOTS).
  - **Trade**: hold on their card to offer a fish (or a bug) from your hold; they tap your card to take it. You can stand together and fish the same water.
- **Under the water together** (the ocean duo, `src/sea/duo.inc`). The shared world is an ocean about two times in five. The same rules as the surface: whoever was down first leads, the other drops in 8 m beside them, and within about 12 m the follower's sea is the leader's: the same seabed (dreamt from where the leader is, as far along as the leader is), the same kelp and stones, the same creatures and schools, the same clock. Their sub shows whichever of the sheet's five views faces you (top, front, side, back, bottom), lit by the water's light (their floodlights glow at the nose), hidden behind any rock or kelp that's nearer, and only through the glass in the cockpit view. The two hulls ease apart rather than pass through each other. Past about 18 m the dreams part; the compass (or the cockpit's sonar, where they're a plum-and-teal blip) shows the way back.
  - **Tap their sub**: a wave. **Tap the compass** (or the sonar on the dash): "come over here".
  - Scans confirm as on the surface (the same bonus and credits). Nothing to trade down there: the sea keeps no specimens.
- Leaving by any gate ends the session; your own gate takes you home. The meeting sky is never written to your map or your save; powering off there wakes you at home.

Transport: ESP-NOW now (`src/sig_transport_espnow.cpp`, no router). A Wi-Fi backend implements the same four calls in `src/sig_transport.h`; it must only make outbound, TLS connections (no listening sockets on the device), keep credentials on the SD card rather than in firmware, and use a fresh random session topic per meeting.
