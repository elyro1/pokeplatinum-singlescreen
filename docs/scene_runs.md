# Scene runs: screenshots and state dumps of one game situation

`tools/scripts/scene.py` starts the game once in a throwaway directory, loads a save, optionally warps or starts a
debug battle, presses keys, takes screenshots (PNG) and state dumps (JSON), and quits. Use it to check a visual change
or to reproduce a bug without touching your own saves and settings. For whole story playthroughs, use the
[gym autoplay tests](autoplay_testing.md) instead.

```sh
# Jubilife at 14:00, wide window: shot once the player has control, and check where the player stands
python3 tools/scripts/scene.py --map 3:174:752 --clock 14:00 --wide --shot field --expect tile=174,752

# Open the field menu and shoot it once it is up
python3 tools/scripts/scene.py --key field:x --shot xmenu=menu

# BW2 battle: the command menu, then the move list
python3 tools/scripts/scene.py --wild 25:5 --set prj.General.BW2BattleVisuals=true \
  --shot battle_menu --key battle_menu:a --shot moves=battle.menu=11+10
```

It prints the paths of the PNGs and JSONs. By default they go to `<build>/scene-shots/<date-time>/`, together with
`settings.ini` (the effective settings), `output.txt` (the game's stdout/stderr) and `log.txt`. `--out DIR` picks
another place.

## Pal Park migration test

`python3 tools/scripts/test_gba_slot.py --build build_linux` checks Slot-2 flash reads and writes, verification, backup failure and interrupted saves. Add `--live /path/to/save.bin` to run a complete transfer into a temporary copy of a Platinum save with the National Dex, no pending Pal Park Pokémon and no clock adjustment required. The test generates a synthetic Emerald header and save and checks both files and both backups after migration.

## Two-game trading test

Run `python3 tools/scripts/test_multiplayer.py --build build_linux --saves 1 2` with two playable
saves and the Linux test bridge. The script runs both games from one temporary directory. It checks
that a second window cannot open the same slot, then trades a test Kadabra for a Starly in the
Jubilife Union Room. It restarts both games and verifies species and personalities, including
Alakazam and both untouched party members. In between it leaves the trade, starts a second session and kills
one game, and checks that the other shows the error and restarts at its save menu. The test uses loopback only
and needs local UDP sockets.

Games from two runs at the same time would find each other. Give each run its own network:
`unshare -rn sh -c "ip link set lo up; exec python3 tools/scripts/test_multiplayer.py --build build_linux"`.

For a LAN check, use two PCs with matching builds, select Automatic on both, and enter the room
at different times. Verify each trainer appears, decline one offer, then complete a trade. Exit and
reopen both saves to check the parties. Leaving the room should return the Multiplayer panel to Idle.

### Broken packets

`test_link_packets.py` checks that another player's broken data can't crash the game. It plays the Underground alone, or
a Union Room activity between two games (`greet draw battle trade records spin`), sends one of the games random and
altered packets, and reports memory errors. It uses `build_linux_asan`, which needs `-Dautoplay_tests=true` too:

```bash
unshare -rn sh -c "ip link set lo up; exec python3 tools/scripts/test_link_packets.py battle --seeds 1 2 --rate 1"
python3 tools/scripts/test_link_packets.py underground --seeds 1 2 3
python3 tools/scripts/test_link_packets.py contest poffin --play --build build_linux
```

`--play` plays through without broken packets, to check that the checks let normal data pass. The games run uncapped,
except for drawing; `--real-speed --limit 330` plays a battle at normal speed. With broken packets, "restarted" is a
pass: the game showed its communication error and went back to the title screen.

## Two modes

**Bridge mode (events).** In a build configured with `-Dautoplay_tests=true`, scene.py drives the game frame by frame
through the test bridge (`src/port/debug/autoplay_test.c`, the same one the gym runners use). Each step waits for a
game event: field control, a map, a menu, the battle command menu, a line of text. A longer intro or a slower load
just makes the wait longer, and a step that never happens fails with a description of where the game is. Each
`--shot` also writes `<name>.json`, a state dump of that frame. `build_linux` is configured this way:

```sh
python3 subprojects/meson-1.12.0/meson.py configure build_linux -Dautoplay_tests=true && make linux
```

The bridge does nothing unless scene.py or a gym runner starts the game, so this build plays normally.

**Frame mode (fixed frames).** Without the bridge, or with `--frames`, scene.py writes a `PLATINUM_AUTOPILOT` script:
keys and shots at fixed frame numbers, with milestones that are only rough guesses (below). It can't dump state or
check conditions.

scene.py prints which mode it uses.

## Render performance

`python3 tools/scripts/benchmark_render.py` compares 2× and 10× at 2160×1000 in Jubilife with a 5× fast-forward
target. It uses scene.py's temporary directory and default settings. It runs in frame mode to avoid a bridge round
trip on each input read. The simulated Left Shift press uses the same speed, audio and VSync controls as a held key.

```sh
python3 tools/scripts/benchmark_render.py --scales 2 5 10 --speed 5 --frames 300
python3 tools/scripts/benchmark_render.py --map 33:40:736 --clock 22:00 --width 1920 --height 1080
```

The script skips startup and the first 90 frames of fast-forward, then checks the map, tile, speed and swap interval.
The speed comes from mean frame duration. Compare median and p95 frame time with the 3.32 ms budget at 5×.
Work includes game logic, rendering and driver stalls. Swap measures presentation. GPU queries cover elapsed time
between rendering commands and can include idle time. These intervals overlap. Fast-forward only draws the frames a
60 Hz display can show, about one in five at 5×. The rest run the game without drawing (`drawn` is 0 in the trace), and
the GPU time leaves them out. Check the renderer name before
comparing machines. A run labeled `llvmpipe` uses software rendering.

Each scale gets its own `frames.csv`, log and effective settings under the printed output directory. Use
`--set prj.Graphics.EmissiveBloom=false` for an effect comparison, or `--speed 1` for normal pacing.

## Steps

Steps are `--shot`, `--key`, `--dump`, `--wait` and `--expect`. In bridge mode **they run in the order given**. Each
step looks for its condition starting from the frame where the previous step's condition held, so
`--key field:x --shot later=field+40` counts both from the same field frame.

| Step | Effect |
| --- | --- |
| `--shot [NAME=]WHEN` | Screenshot `NAME.png`, plus `NAME.json` in bridge mode. Without a name, it is made from WHEN |
| `--key WHEN:KEY[:HOLD]` | Holds a key for HOLD frames (default 4). KEY is a DS button: `a b x y l r start select up down left right`, or `run` (B held). Join buttons with `+` (`b+left`). Frame mode also takes `tab` and SDL key names |
| `--dump [NAME=]WHEN` | State dump only (bridge) |
| `--wait WHEN` | Waits for it, e.g. before an `--expect` (bridge) |
| `--expect CONDITION` | Must hold on the frame the previous step happened, or the run fails (bridge) |
| `--until WHEN` | Keeps running after the last step until WHEN |

A shot name in front of `=` is only taken as a name when it isn't `map`, `tile`, `x`, `z` or `frame`: `--shot map=3`
waits for map 3, and `--shot city=map=3` names that shot `city`.

### Conditions (WHEN)

| WHEN | Bridge mode | Frame mode |
| --- | --- | --- |
| `1234` | Bridge frame 1234 or later (bridge frames count the game's input reads, not rendered frames) | Rendered frame 1234 |
| `title` | Title screen | ~330 |
| `field` | The player has control: field running, not busy or moving, no menu or battle. With `--map`, also on that map | ~1300 |
| `battle` | The battle app is running | ~1300 (the send-out) |
| `battle_menu` | The Fight/Bag/Pokémon/Run menu is up | ~1800 |
| `menu` | A list menu is open (field menu, yes/no, shop) | — |
| `map=3`, `map=jubilife_city` | The player is on that map header (number or `MAP_HEADER_` name without the prefix) | — |
| `tile=X,Z` | The player stands on that tile | — |
| `text~words` | The last dialog text contains these words (any case) | — |
| `menu~choice`, `app~Name` | An open menu has that choice; the running app's function name contains Name | — |
| `path=value`, `path!=value`, `path~text` | Any value in the state dump, e.g. `field.x=12`, `battle.menu=11`, `field.busy=0` | — |
| `...+N` | N frames later | N frames later |
| `...-N` | — | N frames earlier |

`--wait-limit` (default 3600 bridge frames) caps how long each step may wait. When a step times out or an `--expect`
fails, scene.py takes `failed.png`, writes `wait_failed.json` or `expect_failed.json` and exits non-zero.

### What a state dump holds

`NAME.json` holds `frame`, the step's condition, `settings` (the effective content of both ini files plus the
`PLATINUM_*` variables, from `main --print-config`, and the run file scene.py wrote, as written) and `state`, the
bridge snapshot of that frame:

- `app_name`: the running application's main function (`FieldMap_Main`, `ApplicationMain_Battle`, `TitleScreen_Main`).
- `field` (when the field runs): `map`, `map_name`, tile `x`/`z`, `height`, `weather` (overworld weather ID), facing `dir`, `busy`, `moving` and
  `objects` (`[local id, x, z, script]` per NPC) and `wild` (`[species, level, x, z, state, personality, herd, track, activity, step, facing]` per visible wild
  Pokémon; states: 0 idle, 1 asleep, 2 alerted, 3 fleeing, 4 chasing, 5 returning, 6 travelling,
  7 drinking, 8 seeking shelter, 9 sheltered, 10 foraging, 11 playing and 12 on a species-specific trip. Herd 0 means a loner and track 0 means no [tracks](living_world.md#tracks) lead to it).
  [Activities](living_world.md#habits-and-interactions) run during state 0 except for species-specific trips and flinching under shelter. Activity 0 means none, 1–10 are habits and
  11–16 are greetings, tag, sparring, hunting, duets and mimicry, in order (see `include/port/gameplay/wild_activity.h`).
  Both partners share an activity and step number. [Weather reactions](living_world.md#weather-reactions-and-shelter)
  are 17 playing in rain, 18 swimming in rain, 19 soaking, 20 charging, 21 playing in snow, 22 listening and 23 ducking in place.
  [Chain reactions](living_world.md#chain-reactions) are 24 watching, 25 investigating, 26 startling, 27 answering a call,
  28 joining play, 29 splashing back and 30 flinching at thunder. Step 0 is the delay before reacting.
  `reactions` lists `[personality, event, x, z, witness]` per responder. Match the personality to `wild`.
  The coordinates mark the source when it was noticed, or the player's tile for thunder and battles.
  Events 1–9 are a falling Berry, tree shake, alarm, return from battle, call, play, splash, thunder and rustling grass.
  Witnesses 0 and 1 noticed the original event. Witness 2 responded to witness 0.
  [Territorial challenges](living_world.md#territories) use activity 31 when the visitor yields and 32 for a standoff.
  `territories` lists `[personality, left, top, right, bottom, target x, target z, challenging]` per guard.
  The bounds include the edge tiles. The target is the next patrol corner. Only the guard issuing a challenge has
  `challenging` set to 1. Match the personality to `wild` to follow the same guard through a chase.
  [Family groups](living_world.md#family-groups) appear in `families` as `[parent personality, youngster personality, care]`
  for each youngster. Care 0 means no family activity, 1 means the parent is calling or tending the youngster
  (activity 33), 2 means protection from the player and 3 means protection from another wild Pokémon (activity 34).
  During the latter, the wild intruder shares the same activity and step as the family.
  Care 4 marks the youngster being [fed](living_world.md#feeding) at the nest (activity 35).
  `feeding` lists `[parent personality, Berry tag]` from pickup through the handoff. The tag matches
  the preceding `forage` visit. During activity 35, step 4 is the handoff and step 5 the youngster's hop.
  [Nests](living_world.md#nesting) appear in `nests` as `[builder personality, x, z, material, layers, phase]`.
  Material 1 means twigs and 2 means grass. Layers count deliveries from 0 (site chosen) to 3 (finished).
  Phase 0 means heading out for material, 1 gathering, 2 carrying it back, 3 weaving, 4 resting at home,
  5 away and 6 returning home. Match the builder to `families` to see which youngster it protects.
  [Species-specific behaviour](living_world.md#species-specific-behaviour) uses activities 36–39 for tree runs,
  rock training, magnetic gatherings and moon dances in state 12. Step 0 is the approach. Activities 40 and 41
  are Delibird’s parcel and Swinub’s snow search. During 42 both racers line up at step 0, face each other at
  step 1 and run in parallel from step 2. Activities 43–62 are other individual habits (see `wild_activity.h`).
  `quirks` lists `[personality, still, alpha, effect, leg, target x, target z]` for active quirks and stationary poses.
  Alpha 0 uses normal opacity. Gastly cycles from 7 to 31. Effects 1–6 mark a parcel, snow, sparks, stars, glow and raised hands.
  Pachirisu’s legs 0, 1 and 2 lead to its first tree, second tree and back. Targets for racers are their start tiles.
  `cries` gives `[personality, species heard]` on the frame an activity plays a cry. Match the first number to
  `wild` to distinguish a Chatot from the Pokémon it copied.
  Facing is 0 north, 1 south, 2 west or 3 east.
  During [foraging](living_world.md#foraging-and-tree-shaking), `forage` holds `[plant x, plant z, berry tag, age]` and is empty otherwise.
  Tag 0 indicates an ordinary tree. Age is −1 while approaching, then counts in sixtieths of a second from arrival.
  The shake starts at 24 and the nibble at 78. `berry_patches` lists `[x, z, growth stage, berry tag, yield]` for each loaded patch.
  During [environmental play](living_world.md#environmental-play), `play` holds `[kind, target x, target z, age]` and is empty otherwise.
  Kind 1 marks a puddle, 2 a roll in grass and 3 a tree climb. The climber stands beside the target facing it.
  Age is −1 on the way there, then counts in sixtieths of a second.
  Other fields include `tracks` (`[species, level, end x, end z, start x, start z,
  prints, found]` per trail), `snorlax` (0 there, 1 caught, 2 defeated), `clock` (`[hour, minute, second]`), `travellers` (`[road, back, kind, partner, x, z, resting, person, wish]`, [who is on the road](living_world.md#travellers)), `visitors` ([species](living_world.md#visitors) on land and on water) and `birds` (`[species, count, x, z, overhead, startled]` per flock of the scenery's birds).
  `field.wildlife` lists [ambient wildlife](living_world.md#ambient-wildlife) submitted for drawing as
  `[species, x, z, height, action]`. Positions are in tiles, height in world units. `field.comfort` goes
  from 0 to 1 after four to ten seconds without moving. Try `--map 349:272:524 --clock 12:00 --wide
  --env PLATINUM_DEBUG_WILDLIFE=456 --set prj.General.60Fps=false --shot field+10 --shot field+336`.
  `field.wildlife_group` reports `[species, slot, personality, confidence, encouragement]` for individual
  group members. Personalities 0–4 are shy, watchful, curious, playful and bold. Confidence and
  encouragement from settled neighbours range from 0 to 1. To see the three Spheal respond in stages,
  use `--map 165:367:227 --clock 12:00 --env PLATINUM_DEBUG_WILDLIFE=363 --set prj.General.60Fps=false
  --set prj.General.PokemonFollower=false --key field+40:up:8 --dump field+140 --dump field+185 --dump field+230`.
  `field.walking_species` gives the visible follower’s species number, or zero when absent or hidden.
  For the Wooper comparison, use `--map 371:498:840 --clock 12:00 --env PLATINUM_DEBUG_WILDLIFE=194
  --set prj.General.PokemonFollower=true --set prj.General.FollowerWorld=true --set prj.General.60Fps=false
  --story LEAD_PIPLUP=25 --key field+49:b+down:3 --shot field+262`. Repeat with `LEAD_GARCHOMP=25`.
  `field.follower` appears when a [party follower](living_world.md#follower-interactions) is present. It gives the
  tile `x` and `z`, visual direction `dir`, `asleep`, `target` as `[x,z]` and `interest`. Interests are 0 idle, 1 greeting,
  2 play, 3 a younger relative, 4 caution, 5 a cry, 6 a traveller's partner, 7 tracks, 8 Berries, 9 water, 10 a nap
  and 11 flowers. The responding wild Pokémon uses activity 63 for a bow, 64 for play or 65 for following.
  When using `--map`, take a step before checking for the follower.
  `field.social` lists nearby [social interactions](living_world.md#social-interactions) as
  `[local ID, personality, action, other ID, visual direction, symbol, lift, lean]`. The other ID is –1 for the player
  or –2 when alone. Personalities 0–5 are friendly, shy, curious, playful, musical and brisk. Actions 0–7 are
  none, chat, joke, duet, directions, passing nod, greeting and idle habit. Symbols 0–4 are none, dots, question,
  note and smile. Lift is in fx32 and lean is a signed angle with 65,536 units per turn. The list clears during dialogue.
  `field.local_scenes` lists [local scene](living_world.md#local-scenes) actors submitted for drawing as
  `[scene, graphics, species, x, z, direction, lift, effect]`. Positions are in tiles and lift is in world units.
  Props have zero for both graphics and species. Effect 0 means no effect. Effects 2–7 are sparks, stars, drops, eyes, snowball and sigh.
  Effects 9–14 are petals, dust, note, wake, beacon and ball.
  Effects 17–21 are sleep, camp, footprints, meteor and silhouette.
  Effects 22–29 are fossil, lantern, snowman, egg, bottle, X, chest and firework.
  For [rare world events](living_world.md#rare-world-events), `field.rare_event` is the visible event ID
  (1–24 in the order of the discovery table, otherwise 0). `field.discoveries` is the journal bitmask, with
  bit 0 for event 1. Try `--map 426:175:656 --clock 2026-04-13T14:00 --env PLATINUM_DEBUG_WEATHER=0 --shot field+5 --shot field+90`
  for Skitty's reunion, or `--map 373:676:836 --clock 2026-04-16T11:00 --set prj.General.MovingWeather=true --shot field+9 --shot field+50`
  for the rescue on Route 213. Leave the weather override unset for the rescue so the past hour includes the storm.
  To walk the treasure trail without BW2 sprites, try
  `--map 391:178:872 --clock 2026-04-13T14:00 --env PLATINUM_DEBUG_WEATHER=0 --no-bw2 --set prj.General.60Fps=false --run Scenes.discoveries=0FFF --shot field+5 --key field+7:left:60 --shot field+36 --shot field+88`.
  The first two shots keep the 12 original entries (4095). The chest adds bit 22 (4198399).
  Scenery may still hide an actor, so check the PNG as well. To compare days, try the Windworks at
  `--map 200:242:660 --clock 2026-04-12T12:00 --env PLATINUM_DEBUG_WEATHER=0 --set prj.General.MovingWeather=false` and change the date to April 13. Use
  `--set prj.General.VaryLocalScenes=false` to hold the cast fixed across dates.
- `menu`: `kind`, `cursor`, `choices`; `text`: the last save confirmation, battle command prompt or dialog line of 20 or more characters (it stays until the next
  one, so it can be stale); `ui`: the current widget of screens that report one.
- `battle` (while choosing a command): `menu` (1–10 command menu variants, 11 move list), `cursor`, attacker and
  defender `[level or species, HP, ...]` and `moves` (`[move, PP, power, type, class, accuracy, immune]`).
- `heaps`: every live heap with `name`, `size`, `used`, `free` in bytes.
- `party`, `mons` (`[species, level, HP, max HP, personality, egg, held item]`), `money`, `inventory`, `boxed`, `vars` and a few
  story flags the gym runners use.
- `run`: the loaded save's run settings: `seed`, `generator` version, world `code`, `shared`, Nuzlocke `nuzlocke`, `failed`, `balls`, the current `area` with `area_state` (0 open,
  1 caught, 2 failed) and `area_species`, `dead`, `ineligible` and `balls_blocked` (in a battle), plus the rules
  `wild_randomizer` and `exp_cap`. `roamers`: `[state, route, HP]` of Raikou, Entei, Suicune, Latias and Latios.

`--trace` writes every frame's raw snapshot to `trace.jsonl`.

## What it sets up

1. A temporary run dir (in `$TMPDIR`, default `/tmp`). It symlinks the build's assets from `<build>/pokeplatinum`,
   but copies `main` and the save, makes an empty `autosave/`, and writes fresh ini files. It never links saves,
   `*.ini`, logs or `autosave/`, so the game can't write to your files.
2. The boot: in bridge mode it presses A at the title screen and Continue, and B to close the journal, until the field
   or a battle shows. In frame mode it presses fixed keys at fixed frames. `--no-boot` leaves both out.
3. SDL's offscreen video driver and dummy audio. Inherited `PLATINUM_*` variables and `LD_PRELOAD` are dropped.
4. The PNGs, the logs, and deleting the run dir (`--keep` keeps it). The game ignores SIGTERM, so it is killed.

It exits non-zero when the game crashed or timed out, a step failed, or a shot is missing.

## Other options

| Option | Effect |
| --- | --- |
| `--save N` / `--save FILE` / `--save none` | Loads `<build>/pokeplatinum/saveN.bin`, a file there (`aasave1.bin`) or any path, copied to the run dir's `save1.bin`. Default `1`. `none` starts with no save (pair with `--no-boot`) |
| `--map H:X:Z` | `PLATINUM_DEBUG_MAP`: header and tile, see `build_linux/generated/map_headers.h` |
| `--gba FILE.gba` | Copies the ROM and sibling `.sav` to a private `ctrdg/` and selects them for Slot-2. The normal `ctrdg/` directory is never linked. Use `--keep` to inspect both saves and their backups after a transfer. |
| `--shader-pack DIR` | Copies the pack's two optional GLSL files into a private `shaderpacks/Scene/` and selects it. Add `--set sim.Shaders.Target=Screen` for full-screen post-processing. With `--user-ini` or `--set sim.Shaders.Pack=NAME` alone, the selected pack is copied from the build. |
| `--no-bw2` | Leaves the extracted BW2 assets out of the run dir, to check the fallbacks |
| `--story ENTRY[,ENTRY]` | Changes the loaded save before the `--map` warp: `FLAG_X[=0]`, `VAR_X=4`, `ITEM_X=2`, `SPECIES_X` (marks it caught in the Pokédex), `LEAD_X=100` (that species at that level replaces the first party Pokémon), `ROAMER_X=5` (puts an extra roamer from the run file on that route, numbered as in `include/roaming_pokemon.h`; loading a save moves them) and `postgame` (League beaten, National Dex). Names are from `generated/` |
| `--wild S:L`, `--trainer ID[,ID]` | Debug wild or trainer battle |
| `--clock HH:MM` or `--clock YYYY-MM-DDTHH:MM` | `PLATINUM_FIXED_CLOCK`, so lighting and shadows repeat between runs. Without it the real clock is used |
| `--wide` | 2160x1000 window. Widescreen-only bugs don't show in the default 1024x768 |
| `--set FILE.Section.Key=value` | Ini override; `FILE` is `sim`, `prj` or `gameplay`, e.g. `prj.General.GridBag=false`. Naming the section avoids the "key landed in `[Cheats]`" trap. `gameplay.Gameplay.Key=value` goes into the save's run file (it doesn't turn Nuzlocke on), so it needs a save: a new game takes its rules from the setup screen |
| `--user-ini` | Starts from the build's own two ini files instead of the defaults below |
| `--run-file nuzlocke` / `--run-file FILE` | Writes the save's run file (`save1.bin.run.ini`, [nuzlocke.md](nuzlocke.md)): a Nuzlocke run with Poké Balls obtained, or a copy of FILE. The save's own run file in the build is never copied; without this or `--set gameplay...` the save plays with the default gameplay rules |
| `--run Section.key=value` | One run file entry, e.g. `Areas.20=failed`; implies `--run-file nuzlocke`. Applied after `--set gameplay...` |
| `--env NAME=value` | Any other variable, e.g. `--env PLATINUM_BWBATTLE_MOVE_CYCLE=38,90` |
| `--asan` / `--exe PATH` | Runs `build_linux_asan/main` (with `detect_leaks=0`) or another executable, with the build's assets. Bridge mode needs that executable built with the bridge too |
| `--frames` | Frame mode even when the build has the bridge |
| `--timeout S` | Bridge mode: whole-run limit in seconds (default 600) |
| `--visible` | A real window instead of offscreen. In bridge mode the game ignores your keyboard |
| `--strict-config` | Fails when the game reports an ignored ini or run file setting. Those `[config]` lines are always printed |
| `--keep`, `--keep-ppm` | Keeps the run dir or the raw PPMs |
| `--dry-run` | Prints the plan, variables and inis without running |

### Default settings

Without `--user-ini` the run gets only these keys, and the game's defaults for the rest:

- `sim_config.ini`: `InternalResolutionScale=2`, 1024x768 window, `ScreenLayout=top_only`, `VsyncInterval=0`,
  `CapFrameRate=true`, `MasterVolume=0`, log file and crash handler on.
- `sim_config_prj.ini`: `60Fps=true`, `EnableAsserts=true`, `Autosave=false`, `WalkThroughWalls=false`,
  `DisableRandomEncounters=true`. That also turns off the visible overworld encounters; pass
  `--set prj.Cheats.DisableRandomEncounters=false` to see them.

`CapFrameRate=true`, `FullScreen=false`, `Autosave=false` and `WalkThroughWalls=false` are applied last, even over
`--set` and `--user-ini`: uncapped, frame mode's numbers mean nothing, and walking through walls makes collision tests
meaningless.

## Things to know

- Water animates and NPCs wander, so shots taken a few frames apart differ even with a fixed clock.
- A shot is the window as drawn, so the PNG has the window's size. `InternalResolutionScale` changes the detail, not
  the size.
- An event can come a frame before its graphics: `menu` holds as soon as the menu's choices exist. Add `+N` when a shot
  catches an opening animation.
- OAM lags VRAM by one frame on this port, so a one-frame flash needs a shot on every frame around it
  (`--shot f0=menu --shot f1=menu+1 --shot f2=menu+2`).
- `python3 tools/scripts/test_scene.py` tests the script itself; add `--live --build build_linux` to also run two
  short scenes.
