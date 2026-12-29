# Automated gym story tests

The story scenarios cover all eight gyms in Platinum order, Victory Road, the
Elite Four and Cynthia. Start a fresh game or resume from a checkpoint. At the
requested endpoint, the runner saves through the in-game menu or the Hall of
Fame sequence and restarts the game to verify the badges and test party.
The test party is designed for progression and stability checks.

`sim_autopilot.cpp` and `PLATINUM_AUTOPILOT` remain independent and unchanged. They
can still reproduce bugs using their existing frame scripts.

## Build and run

Linux is currently required. Use the normal native build dependencies and an
already extracted runtime from your own ROM. Enable the test bridge explicitly:

```sh
python3 subprojects/meson-1.12.0/meson.py configure build_linux -Dautoplay_tests=true
ninja -C build_linux main
python3 tools/autoplay/first_gym.py --build build_linux --output /tmp/platinum-first-gym
```

### Run a scenario from saved progress

From the repository root, use `python3 tools/autoplay/run.py list` to see each
scenario's starting checkpoint and endpoint. Most commands run all three BW2
configurations in parallel. Use `--case missing`, `--case disabled` or
`--case enabled` to narrow the selection, or `--jobs 1` to run sequentially.

| Command after `python3 tools/autoplay/run.py` | What runs |
| --- | --- |
| `matrix` | Fresh stories through Gym 7 followed by all interactions. |
| `story --until gym3` | Fresh stories through Gym 3. Choose `gym1` through `gym8` or `league`. Defaults to Gym 7. |
| `gym7` | Snowpoint Gym and Candice from the Snowpoint City save. Each of `gym1` through `gym8` runs just that gym chapter. |
| `matrix --until gym8` | Fresh stories through Volkner and all interactions. |
| `to-gym8` | Continue from the Icicle Badge through Galactic HQ, Spear Pillar, the Distortion World and the Beacon Badge. |
| `distortion-world` | From the Spear Pillar save inside 1F through Giratina and the exit to Sendoff Spring. |
| `dw-boulders` | Solve the three pits on B6F from the Azelf boulder save. |
| `gym8` | Go from the lighthouse save through all three gear rooms, defeat Volkner and reload all eight badges. |
| `league` | Continue from each Beacon Badge save through Cynthia and reload the Hall of Fame save. |
| `victory-road` | Cross the cave from the south Pokémon Center through the north exit. |
| `elite-four` | From the rival and badge check through Lucian. |
| `cynthia` | Enter the Champion room from the Lucian save, defeat Cynthia and verify the championship after reload. |
| `mt-coronet` | The trip from Lake Verity through Mt. Coronet to Route 216. Other story chapters work the same way. |
| `interactions` | All interaction checks from each case's Relic Badge save. |
| `menus` | Start menu and disposable trial, including evolution, medicine, doubles and Safari captures. |
| `supplies` | Hearthome shopping after the menus checkpoint. |
| `wild` | Route 208 switching, victory and capture from the supplies save. |
| `pc` | Storage checks using the Pokémon caught in the wild chapter. |
| `mall` | Veilstone department store and final reload. |
| `replay --failed latest` | Failed chapters from the most recent run with failures. |

For example, to check a change to the PC, preview the selected inputs and then
run the same scenario across all configurations.

```sh
python3 tools/autoplay/run.py pc --dry-run
python3 tools/autoplay/run.py pc --all-configs
```

The runner looks under `<build>/autoplay-runs/` for the latest passing suite
with the right checkpoint in each case. This includes earlier `gym7_matrix.py`
results. Pin the source with `--source DIR`, where DIR contains `summary.json`.
The story and interaction routes have independent saves even when names match.
For example, `route215` selects the story branch and `interaction-route215`
selects the post-PC branch. A missing input stops the command before any games
start. To create all interaction checkpoints from scratch, run
`story --until gym3` followed by `interactions`.

The runner checks the project configuration, asset mode and save/run-file pair
and copies the inputs into a new evidence folder. New reports also record SHA-256
hashes of both files. Reuse across executable rebuilds is intentional. The current
executable must stay the same throughout a run. Use `--output DIR` for a new
destination. For a repeat with identical starting saves, pass the previous
focused run as `--source DIR`. Its `input/` copies stay available even when
the original matrix is gone.

Each focused run saves and restarts the game at its endpoint. Intermediate
chapters compare party identities and held items, badges, boxes, inventory,
money, registered item and message frame. Gym endpoints retain the badge checks.
Each scenario checks the renderer when combat menus appear. A PC-only run can
pass with zero combat frames. The full matrix still requires combat and checks
visible wild encounters.

### Replay failures

```sh
python3 tools/autoplay/run.py replay --failed latest --dry-run
python3 tools/autoplay/run.py replay --failed latest
python3 tools/autoplay/run.py replay --failed latest --case disabled
python3 tools/autoplay/run.py replay --failed latest --only wild --all-configs
```

Replace `latest` with a run directory or its `summary.json` to select an exact
failure. Replay defaults to failed cases only. Use `--only NAME` to select one
failed chapter and `--all-configs` to compare it across all three cases using
their own checkpoints.
Blocked suites have no failure to replay. Original logs and reports are preserved.

For a controller failure, replay starts immediately before the failed chapter
and stops after verifying that chapter's save. A failure during the disposable
trial restarts at the Relic Badge because the menus save predates the trial.
Earlier reports without a chapter label use the last checkpoint to infer the
failed chapter. A failure of the runner's checks on a completed suite repeats
the original scope. Replay runs the current code with normal game randomness,
so battles and encounters can differ from the original trace.

### Fresh story and interactions in all three BW2 configurations

After building the test bridge and extracting both ROMs, choose one command from the repository root.

```sh
python3 tools/autoplay/run.py matrix
python3 tools/autoplay/run.py matrix --until gym8
python3 tools/autoplay/run.py matrix --until league
```

The original `python3 tools/autoplay/gym7_matrix.py` command still works.

| Case | Optional BW2 assets | BW2 settings | Expected combat renderer |
| --- | --- | --- | --- |
| `missing` | Omitted from the runtime copy | On | Platinum fallback |
| `disabled` | Present | Off | Platinum |
| `enabled` | Present | On | BW2 |

Each case starts fresh and reloads seven badges after Candice, eight after Volkner,
or eight badges and a Hall of Fame victory after Cynthia.
It then runs the full interaction suite from **that case's Gym 3 save and run file**.
If the story fails after Gym 3, the interaction run can still provide evidence.
Without that checkpoint pair the interaction run is marked blocked.

The matrix runs three cases concurrently. Use `--jobs 1` for one at a time or
`--case enabled` to repeat just one case. Only `--case missing` works without
extracted BW2 assets. The matrix toggles BW2 battles, sprites, followers, mounts,
overworld encounters, living world, wild chase, fast wild intros and arena effects.
Town routines, sleeping townspeople, travellers, moving weather and autosave stay off.

The runner prints the new `gym7-<timestamp>`, `gym8-<timestamp>` or `league-<timestamp>` directory under `build_linux/autoplay-runs/`. Use `--build PATH` for another build or `--output PATH` for a new output directory.
Each case keeps its project INI, a story log, `interactions.log`, and the two
evidence directories. Follow a log with `tail -f` to see the current objective.
The top-level `summary.json` links to the reports. The command exits nonzero for
failed or blocked runs, mixed or missing combat renderers, unexpected visible
encounters, configuration warnings, changed binaries or missing required checks.
The matrix uses ordinary gameplay rules so the Potion check must run.

### Single scenarios

The output directory must not already exist. The runner copies runtime assets
from `build_linux/pokeplatinum` and the executable from `build_linux/main`. It
excludes saves, backup saves, and user settings. It writes its own settings into
the copied runtime. It does not update the packaged executable or player saves.
Inherited debug/cheat environment variables and `LD_PRELOAD` are excluded from
the child process.

The default run uses SDL's offscreen OpenGL driver, dummy audio, 1x internal
resolution, 60 FPS game logic, Smooth battle pacing, the standard battle view,
and uncapped presentation. Use `--visible` to watch the game on the desktop.
The game still renders; this is not a renderer-free simulation. A functioning
OpenGL driver and the local extracted Platinum assets are required.
Pass `--without-bw2` to omit the optional `bw2/` directory from the runtime copy.
This leaves the installed files intact and records the choice in `report.json`.

Use `--stop-after CHAPTER` to end a low-level run early and verify the reloaded
save. The chosen chapter must follow `--start-after` if supplied.
Options include `--timeout` (whole-run seconds) and `--max-frames` (logical input
frames). The first scenario defaults to 1800 seconds and 180000 frames; the
second defaults to 3600 seconds and 350000 frames; the third defaults to 5400
seconds and 500000 frames; the fourth defaults to 7200 seconds and 650000
frames; the fifth defaults to 9000 seconds and 800000 frames; the sixth defaults to
12000 seconds and 1100000 frames; the seventh to 18000 seconds and 1600000 frames.
The eighth allows 30000 seconds and 2600000 frames. The League allows
36000 seconds and 3200000 frames. Creating a file named `cancel` in the
output directory stops the run with a failure report. The bridge also terminates
if the controller disconnects or supplies no input for 30 seconds.

For a normal build, configure `-Dautoplay_tests=false` and rebuild. The bridge
source is excluded and its observation calls compile to no-ops. Even a test
build behaves normally without the runner's private descriptor environment.

## Custom settings

All gym runners and `interactions.py` accept these optional config files:

| Option | Settings | Runtime filename |
| --- | --- | --- |
| `--sim-config PATH` | Display, resolution, frame cap, layout, and input settings | `sim_config.ini` |
| `--project-config PATH` | Battle view, speed and text, graphics, and other project settings | `sim_config_prj.ini` |
| `--run-file PATH` | The save's gameplay rules and Nuzlocke state ([nuzlocke.md](nuzlocke.md#run-files)); needs `--checkpoint` | `save1.bin.run.ini` |

For example, reuse your saved battle view and speed settings:

```sh
python3 tools/autoplay/first_gym.py --build build_linux --visible \
  --project-config build_linux/pokeplatinum/sim_config_prj.ini \
  --output build_linux/autoplay-runs/custom-tab
```

Supply any combination of the three options. Each supplied file replaces the
corresponding isolated runtime file in full before the game starts; it is not
merged with the runner's settings. Missing keys follow the game's normal config
loading behavior. Files you do not supply retain the runner's existing defaults.
A fresh run takes its gameplay rules from the new-game setup screen. The bot keeps
the screen's defaults unless `--setup` names other choices, for example
`--setup randomized` (all four randomizers) or
`--setup randomizer=on,level-cap=hard,mode=nuzlocke`, or replays a
[world code](randomizer_seeds.md) with `--setup code=1FY0-8SVZ-VGSS`; `--help` lists the rows and
values, and `report.json` records them under `setup`. A
checkpoint run uses the run file next to the checkpoint when `--run-file` isn't
given; every saved `checkpoint-NAME.bin` gets one, so keep the two together.
Paths are relative to the directory you run the command from. Missing or unreadable
files fail before the output directory is created; INI syntax and values are
handled by the game's normal loaders.

The runner copies the supplied bytes, so changes during the run affect only the
isolated copies under `OUTPUT/game/`. Those copies also remain in use for the
save/reload verification. `report.json` records the original absolute paths and
SHA-256 hashes under `custom_configs`. Your source settings and saves stay intact.
`--visible` still controls whether the runner selects SDL's offscreen driver.

These options change the settings used by the test; the controller still follows
its authored route and does not exercise the TAB menu itself. Some settings, such
as overworld encounters, can change behavior enough to require controller changes.

## Test fixture and allowed actions

The bot completes naming and starter selection through ordinary controls. Once
the starter gift exists, the bridge replaces that party once with:

| Pokémon | Level | Moves |
| --- | --- | --- |
| Mew | 100 | Psychic, Aura Sphere, Flamethrower, Thunderbolt |
| Bibarel | 20 | Surf, Waterfall, Rock Climb, Rock Smash |
| Tropius | 20 | Cut, Fly, Strength, Defog |

The fixture has fixed IVs and personalities and uses the player's original
trainer details for obedience. Its installation is the only direct gameplay
state mutation in the gym runners. The interaction runner also uses a disposable
Hearthome fixture and dedicated battle setups described below. Outside those
fixtures, badges, story flags, key items, collision, encounters, HP, PP and
opponents follow the game's ordinary rules. The game resolves every battle. Existing
default gameplay rules remain in effect unless a checkpoint's run file changes them.
Normal story gifts may add party members later; checkpoint validation checks
that the three original test Pokémon remain at the front of the party.

After setup, the controller supplies DS buttons and touch coordinates before
the normal input edge/repeat processing. Menus and battles consume those inputs
normally. The bridge never returns fabricated menu results or battle commands.

## Controller and route

`src/port/debug/autoplay_test.c` provides read-only observations and an inherited local
socket protocol. It exposes application identity, dialogue, menu choices,
battle choices, party state, story variables, map coordinates, nearby objects,
and loaded collision tiles, including the rotating Eterna gym clock collision. The game waits for one input response per logical
frame; rendering speed does not determine route timing. The snapshot also lists every live heap's size and free
bytes. [scene.py](scene_runs.md) uses the same bridge for short event-driven screenshot runs.

`tools/autoplay/first_gym.py` owns the story route and decisions. Its route covers
the opening rival encounter, starter battle, Lake Verity, Rowan's laboratory,
the parcel, catching tutorial, Jubilife and Pokétch campaign, Route 203, the
Oreburgh mine, healing, and Roark. A local A* search follows known collision
tiles and avoids NPCs. Party followers and wild overworld sprites do not block
the player, so paths may cross them when no short detour exists; a follower
standing behind the player must not seal a one-tile corridor. Authored objectives
select doors and story interactions;
blocked movement edges are learned with bounded retries. Collision knowledge
follows the shared map matrix across town/route boundaries; unloaded tiles do
not erase it. Clock-state observations invalidate the Eterna gym cache after
rotations, including the final layout needed to leave after Gardenia.
Navigation holds B to run wherever the game permits, including
while a step finishes. B is released for dialogue, menus, and battles. Movement
finishes one step before the next direction is chosen.
Steering stays held through turn animations so Cycling Road's automatic
downhill movement cannot cancel a turn.
Door approaches keep replanning across adjacent overworld headers. Failed-edge
memory resets on a change of height layer, so bridge railings do not block the
ground route underneath; small model offsets on the same floor preserve that
memory. Route 215 uses an explicit waypoint to approach beneath its western
bridge.

Muddy bike slopes count as walls unless the player is cycling. When an NPC
stands on a route waypoint, the bot waits for it to move on; one whose own walk
needs the player's tile never does, so after two seconds next to it counts as
arrival.

Ordinary dialogue advances automatically. Menu policies handle supplied rival
names, declining nicknames, story confirmations, and saving. Battle choices
score legal damaging moves using PP, power, physical/special stats, STAB,
the repository's type chart, accuracy, and reliable knockout estimates. After a
faint, the replacement is the first party member after the lead that the game
accepts; one it refuses (fainted, already out) is skipped with the touch Cancel
button. An
engine observation accounts for reported immunities without consuming RNG.
No LLM or external service is used while playing.

`tools/autoplay/second_gym.py` extends that route through the Jubilife Galactic
tag battle, Ravaged Path and Rock Smash, Floaroma Meadow and the Works Key,
Commander Mars at Valley Windworks, Cheryl in Eterna Forest, and Eterna's gym
clock trainers and Gardenia. It uses the shared driver without changing the
first-gym target. Battle observations identify the active player Pokémon and
an opponent that has not fainted, including target selection in double battles.

`tools/autoplay/third_gym.py` adds the Explorer Kit, Cynthia's Cut gift, the
Galactic Eterna building and Commander Jupiter, the bicycle and Cycling Road,
Route 207, Mt. Coronet, Hearthome's Contest Hall, and Fantina. The controller
uses the normal Bag UI to mount the bicycle. The single-screen grid bag reports its
selected cell, columns and item count, and the bot steps through each pocket's cells
in order until the Bicycle is selected. Read-only observations expose
Hearthome's randomized floor clue and symbol; the route approaches the clue
and selects the matching door in each dark room. It never sets puzzle answers,
story flags, badges, items, or avatar state.

`tools/autoplay/fourth_gym.py` continues from Fantina through Route 209, Solaceon,
Route 210 and Route 215 to Veilstone, heals there, and clears Maylene's gym.
On both trips north from Solaceon and in the interaction suite, the walker takes
the grassy lane behind Ava and Matt to avoid carrying a burn into Route 215.
The gym's punching bags slide along fixed tracks and topple the tire stacks that block
the way. A breadth-first search over the bag rules (read from
`src/overlay008/gym_features.c`), the gym's collision and the live bag, stack and
trainer positions finds the fewest kicks that open a path to Maylene. Trainers who
spot the player walk up and stay where they battled, which can close a corridor,
so the route plans again whenever people moved or a bag stopped somewhere
unexpected. Kicks are ordinary walks into a bag. The route then beats Maylene for
the Cobble Badge.

`tools/autoplay/fifth_gym.py` continues with the counterpart's call for help outside
Maylene's gym: a tag battle against two Galactic grunts, then Looker's search of the
Galactic warehouse, which opens the way to Pastoria. The route takes Route 214 to
Valor Lakefront, passes through the Hotel Grand Lake lobby (the hotel grounds are
walled off from the beach), follows Route 213 west, heals in Pastoria and beats the
rival at the gym door. In Wake's gym three buttons set the water level, and the level
decides which steps between the raised floors are open. On entry and after every
change, the bridge reports for each of the three levels which directions every tile
blocks, simulated with the game's own collision against that water height (then
restored). Only loaded map blocks have terrain, so the report marks the others unknown
and repeats whenever the player enters another quarter block; the bot merges the
reports and plans again with the new tiles, treating unknown ones as open. A breadth-first search over tile and water level finds the shortest walk to
Wake, where stepping onto a button of another colour presses it. Trainers who spot the
player stay where they battled, so the route plans again after every battle.

`tools/autoplay/sixth_gym.py` follows the story after Wake: the bomb at the Great Marsh
gate, the grunt's flight along Route 213 (Looker), back through the hotel lobby to Valor
Lakefront, where beating the grunt earns Cynthia's SecretPotion. The bot then flies to
Solaceon (Pokémon menu, Tropius, Fly, then the town map cursor, which the bridge reports
in map blocks), cures the Psyduck on Route 210 for Cynthia's Old Charm, crosses the foggy
north of Route 210 to Celestic Town, beats the grunt at the ruins and Cyrus at the mural,
and receives Surf. It flies to Jubilife and surfs across Route 218: in this chapter only,
the walker counts river and sea tiles as passable and starts Surf with A and the game's
own prompt where its path first meets water. In Canalave it heals, beats the rival on
the bridge and climbs Byron's gym. The gym's lifts each shuttle between two stops, some
between floors; stepping onto a lift where it stands rides it. A breadth-first search
over tile, floor and the lift positions (the save's platform bits, reported by the
bridge), with the per-floor collision and lift paths read from
`src/overlay008/gym_features.c`, finds the way to Byron and plans again after every
trainer battle. If a trainer interrupts a step, new dialogue and battle events
reset the stall timer. The bot waits for four consecutive idle field frames
before checking the lift's destination. A stalled battle still times out.

`tools/autoplay/seventh_gym.py` walks out of Byron's gym (the lift search again), follows
the rival to the Canalave library (he lets the player in once a party member knows
Strength, which Tropius does, so Iron Island is not needed), hears Rowan's plan and
the Lake Valor explosion, then flies to Veilstone and takes Route 214 to the drained Lake
Valor and Commander Saturn in Valor Cavern. It flies to Twinleaf for Mars at Lake Verity,
then to Celestic, where it restores HP and PP at the Pokémon Center before the long
stretch of encounters through Route 217. It crosses Route 211 and Mt. Coronet's north rooms to Route 216. There
the walker is allowed to clear field move obstacles: a Rock Smash rock or Cut tree in
the path costs extra and is cleared with A and the game's prompt; a boulder counts as
passable when the tile behind it is free and is pushed with Strength. Routes 216 and 217
(Maylene's scene) lead to Acuity Lakefront and the rival, then Snowpoint City.

Candice's gym is ice: the player slides until something stops them, slopes change the
speed, and a snowball only breaks when hit fast enough, all depending on sub-tile
terrain heights. Rather than simulate that, the bot learns each slide by trying it: it
records where a direction from a resting tile ends and which tiles it crossed, and
assumes it repeats while no object (snowball or trainer) on those tiles changed. A
breadth-first search over the learned slides heads for Candice, or else for the nearest
slide not tried yet. This takes a few hundred slides (about 65k frames).

## From Snowpoint to the Beacon Badge

With passing Gym 7 results, run `python3 tools/autoplay/run.py to-gym8` once.
Then rerun any of the following chapters by name. Each starts at the preceding
save in its own configuration. Use `run.py list` for the exact pairs.

| Stage | Chapters in order |
| --- | --- |
| Lake Acuity and Team Galactic | `lake-acuity`, `galactic-key`, `galactic-hq` |
| Mt. Coronet and Spear Pillar | `mt-coronet-summit`, `spear-pillar` |
| Upper floors | `dw-b1f`, `dw-b2f-cynthia`, `dw-b3f-cyrus` |
| Boulders and inverted waterfall | `dw-uxie-boulder`, `dw-mesprit-boulder`, `dw-azelf-boulder`, `dw-boulders` |
| Cyrus and Giratina | `dw-b7f`, `giratina` |
| Rowan, Route 222 and Sunyshore | `sandgem`, `sunyshore`, `lighthouse`, `beacon-badge` |

`eighth_gym.py` reads terrain from the local Platinum extraction. It routes
between warp panels at HQ and uses observed height layers and Rock Climb to
ascend Mt. Coronet. It picks up two hidden Full Restores on the northern
slopes and 5F. Older summit saves retrace those steps to collect the items.
After the Spear Pillar grunts, the bot restores the lead's HP and cures any
status condition before approaching Mars and Jupiter. During the tag battle
it can use the remaining medicine for confusion, a status condition or HP
at half or below, subject to the run's battle item rules.

In Sunyshore it plans over the player's tile and gear
rotation and checks each button against the live gym state.

`distortion_world.py` follows named waypoints. Floor and ceiling segments use
(x, z), wall segments use (z, y). The controller checks gravity transitions,
story events and each boulder's landing flag. It drops all three rocks before
taking the central lift down once. B6F pushes start from observed positions,
which can differ after a reload.

For manual diagnosis, `record_route.py` starts a window on an isolated copy
of a checkpoint, presses through the title screen and hands control to the
keyboard. Close the window to finish. The trace and last save stay in the
output directory. Autoplay runs independently of this recording. Set `RUN`
to the evidence directory from `to-gym8` or `matrix --until gym8`.

```sh
python3 tools/autoplay/record_route.py --output build_linux/autoplay-runs/dw-recording-01 \
    --checkpoint "$RUN/disabled/eighth_gym/checkpoint-spear-pillar.bin"
```

## From the Beacon Badge to the Hall of Fame

Run the following from the repository root. The first command shows the selected
Gym 8 checkpoint for each configuration. Use `--source DIR` to pin a Gym 8 run.

```sh
python3 tools/autoplay/run.py league --dry-run
python3 tools/autoplay/run.py league
```

Once the run passes, each chapter below can be rerun by name across the three
configurations. For example, `python3 tools/autoplay/run.py bertha` starts
from Aaron's save. Add `--case enabled` to run only the BW2 version.

| Stage | Chapters in order |
| --- | --- |
| Leave Volkner's gym, get HM07 from Jasmine and travel north | `waterfall`, `route-223` |
| Victory Road bridges, Strength puzzle, underground lake and final climb | `victory-road-2f`, `victory-road-b1f`, `victory-road-falls`, `victory-road-exit` |
| Rival battle, healing and badge check | `league-rival` |
| Elite Four | `aaron`, `bertha`, `flint`, `lucian` |
| Champion battle and Hall of Fame | `cynthia` |

`league.py` checks each boulder push and the victory flag for each League
opponent. Before Aaron, it buys ten Full Restores at the League shop.
If battle items are allowed, it uses one when the lead is confused, has a status condition
or falls to half HP or less. After each Elite Four battle it heals the lead
if injured, checks that one item was consumed and saves the checkpoint for
the next opponent.

After defeating Cynthia it waits for the Hall of Fame ceremony
and the start of the credits, when the game has finished saving. It copies
that save as `checkpoint-cynthia.bin` with its run file, restarts the game and
checks the party, eight badges, Cynthia victory flag, game completion flag
and Hall of Fame victory count. The credits do not need to play to the end.

## General interaction scenario

`tools/autoplay/interactions.py` continues from Fantina's save with system
interaction checks. The `menus` chapter discovers the start-menu entries on
the loaded save. It uses the test bridge to wait for each screen to accept input
and records the pages, slots and apps it reaches in `report.json`.

| Entry | Checks |
| --- | --- |
| Pokédex | Move the search cursor, cancel, open a seen species and cycle its available tabs back to the first. |
| Pokémon | Cycle the lead's summary pages, inspect move details and switch between stats, EVs and IVs. Visit every party slot on Trainer Memo, including Eggs, then return to the lead. Open and cancel Switch, Item, HMs and the Pokédex shortcut when offered. |
| Bag | Visit all eight pockets and return to the starting pocket. Both grid and list layouts report the selected item ID. |
| Pokétch | Cancel the app picker and cycle through every visible app back to the original when multiple apps are available. |
| Trainer card | Flip the card twice, open the badge case with X, select the second badge, press A and close with B. |
| Options | Change and restore each of the six settings, then reach Close. |
| Save and Quit | Cancel both confirmations. Save normally at the end of the chapter. |

The chapter also uses the Town Map, Journal and Bicycle from the Bag. It moves the
map cursor out and back, closes the Journal, and verifies both cycling and walking.
Before saving it checks that party order, identities, held items, badges, PC contents,
inventory, registered item, message frame and money are unchanged.

### Disposable interaction checks

After writing `checkpoint-menus.bin`, the runner changes the message frame in
Options, confirms it, saves in the working copy and restarts the game. It checks
the changed frame in the reloaded save. Only this process accepts the second
fixture, once, in Hearthome with field control. The fixture replaces the lead
with a level 15 Abra that knows four moves, sets money to zero and supplies a
Bag containing a Town Map, Potion, Antidote, TM17 and two Rare Candies.

| Check | Expected result |
| --- | --- |
| Options heap use | Open and close Options five times. Ignore the first sample, then fail if any continuously observed heap grows on every return to the field. This catches steady growth, not every possible leak. |
| Pokétch controls | On available apps, toggle the clock backlight, calculate 7 + 4, reset the pedometer, check the party count and cursor, move the Dowsing Machine cursor out and back, and check that Hearthome has no wild encounter methods. Other apps get navigation coverage. |
| Registered item | Register the Town Map, open it with Y, close it and deselect it. |
| Party order | Swap slots one and two, then swap back. Check the full party after each switch. |
| Held items | Give Abra the Potion, swap it for the Antidote, then take it back. Check held items and Bag counts. |
| TM | Teach Protect over Teleport and verify the other three moves are unchanged. Record the remaining TM count. |
| Evolution | Follow the fade and sprite alternation. Cancel at level 16 and verify the original sprite animation. At level 17 observe Kadabra’s animation, cry, evolution log and final fade. Check identity, species, level and candy counts. |
| Mart | Verify the insufficient-funds message and unchanged balance and stock, then sell the Potion for 150. |

### Battle checks in the disposable trial

After leaving the Mart, the disposable trial honors `BW2BattleVisuals` just like the
story. The `battle:double` report records the requested setting, asset availability
and renderer (`BW2`, `Platinum` or `Platinum fallback`). Both allies must reach move
selection with the expected renderer in a four-battler victory against Twins Liv and Liz.

When battle items are allowed, the fixture supplies one Potion and sets the third
party member to 20 HP below maximum. The bot uses the battle Bag on that reserve
before choosing the partner's command. After battle it verifies the same Pokémon
gained 20 HP and exactly one Potion was consumed. With `prohibitBattleItems=true`
only this check is marked skipped. The earlier evolution check allows extra frames
for the congratulations fanfare because audio runs in real time even when uncapped.

The bridge then moves the player to Great Marsh Area 5 and starts a Safari
session with 30 balls. It selects a level 20 species missing from the caught
Pokédex and sends it through the field's Safari encounter handler. Admission
dialogue and random encounter tables are outside this check. Use a standard
run for this test because Nuzlocke rules block a second catch in one area.

| Report entry | Required transitions |
| --- | --- |
| `safari:registration` | Throw Safari Balls, catch the target, fade to the new entry, wait for the Pokédex to accept input, close it and return to the field. BW2 must stop drawing before the entry opens. |
| `safari:repeat` | Catch the same species again without entering any Pokédex registration stage. |

Each encounter checks the remaining Safari Balls, the caught flag and the
number of matching Pokémon across the party and PC. A wild Pokémon can flee
after breaking free. The runner retries each escape with the remaining balls
from the same session. Running out of balls before both catches fails the check.

The runner stops the trial, restores the original `menus` checkpoint and run file
in its isolated runtime, and reloads them before continuing. The `trial:restored`
check compares the same values as the pre-save check. A run resumed after
`menus` skips the menu and disposable checks. Use `--start-after relic-badge`
to include them. These checks cover input and game state, not pixel output.

### Story interactions

The scenario buys Poké Balls and Potions in Hearthome, finds ordinary wild
encounters, switches to Bibarel and back to Mew, wins a wild battle, and catches
another Pokémon. The bot walks toward a visible Pokémon on grass when one is
available. Otherwise it walks between grass tiles. If the opponent escapes, for
example with Teleport, the bot retries the affected battle up to five total
attempts. It checks Poké Ball consumption against the number of throws in each
attempt. The ordinary catch uses the same transition
checks, including whether the target already has a Pokédex entry. The scenario
does not change gameplay configuration.

It deposits the caught Pokémon in a PC Box. In Move Pokémon it combines the
held-item and circle filters, reopens the bar to verify both are active, clears
them and moves the Pokémon to an empty slot. It cycles through all three
comparison pages if Compare Pokémon is available, then withdraws the Pokémon. It checks the species, personality,
held item and original contents of the other slots. It then travels through Solaceon and Route
215 to buy items in Veilstone's department store. Purchases must add the requested
quantity and deduct money. The final ordinary save is reloaded to verify party
identities, held items, Box contents, inventory, money, registered item, message
frame and badges. After fixture setup, all actions use normal buttons and touch
input. The bridge reports inventory, PC and UI state. The battle party observation includes the displayed slot
order, which changes after switching.

```sh
python3 tools/autoplay/interactions.py --build build_linux \
  --checkpoint build_linux/autoplay-runs/third-gym-06/checkpoint-relic-badge.bin \
  --start-after relic-badge --visible \
  --output build_linux/autoplay-runs/interactions
```

In addition to the story checkpoints, this scenario accepts `relic-badge`,
`menus`, `supplies`, `wild`, `pc`, `solaceon`, `route215`, `route215-west`,
`route215-central`, and `veilstone`. Each checkpoint is an ordinary
save. `report.json` includes a `checks` object with evidence for each interaction
executed in that run. Checks before a resumed milestone are skipped, so use the
Relic Badge checkpoint when validating the entire interaction scenario.

NPC interactions use a progress-aware stall limit, plus a hard total limit.
Long battles and badge/item fanfares can finish without consuming one short
combined dialogue deadline; stalled interactions and repeating text still fail.
This is not yet a full-story bot or a general solver for arbitrary menus and puzzles.
Runs use the game's ordinary random seeds and record observed state and inputs;
the trace is diagnostic evidence, not a promise of deterministic RNG replay.

## Evidence and focused reruns

Use an output directory under `build_linux/autoplay-runs/` to keep checkpoints
across reboots; `/tmp` evidence is temporary. These build outputs are ignored by Git.

Each output directory contains:

- `report.json`: pass/fail, fresh-start status, executable hash, failure
  objective, final state, elapsed time, battle count, and total input frames.
- `trace.jsonl.gz`: observations, route objective, and input response, one
  line per frame in which anything but the frame counter changed (a gap in
  `frame` repeats the previous line). Read it with `zcat` or `gzip.open`.
- `game.log`: game and bridge diagnostics; `log.txt` and `log.prev.txt` are the
  game's own logs ([crash reports](crash_reports.md)).
- `controller-error.txt` and `story-test.ppm`: failure details and a
  screenshot when the renderer remains responsive.
- `checkpoint-*.bin`: ordinary saves made through the game's Save menu at
  milestones.

The copied runtime under `game/` (about 360 MB) is deleted when the run ends;
pass `--keep-runtime` to keep it for inspection.
- `coal-badge.ppm`: a screenshot after defeating Roark, when that milestone
  is reached.

For development, resume a saved milestone explicitly:

```sh
python3 tools/autoplay/first_gym.py --build build_linux \
  --checkpoint /tmp/platinum-first-gym/checkpoint-parcel.bin \
  --start-after parcel --output /tmp/platinum-first-gym-rerun
```

The second scenario has its own entry point:

```sh
python3 tools/autoplay/second_gym.py --build build_linux \
  --output /tmp/platinum-second-gym --timeout 3600 --max-frames 350000
# For focused work beyond Roark, reuse an ordinary first-gym save:
python3 tools/autoplay/second_gym.py --build build_linux \
  --checkpoint /tmp/platinum-first-gym/checkpoint-coal-badge.bin \
  --start-after coal-badge --output /tmp/platinum-second-gym-rerun
```

Supported first-gym starting milestones are `starter`, `parcel`, `school`,
`jubilife`, and `oreburgh`. The second scenario also accepts `coal-badge`,
`ravaged`, `floaroma`, `mars`, `windworks`, and `eterna`, and writes `forest-badge.ppm` at its target.
The third scenario also accepts `forest-badge`, `cut`, `jupiter`, `bicycle`, and
`hearthome`, and writes `relic-badge.ppm`. The fourth also accepts `relic-badge`,
`solaceon`, `route215`, `route215-west`, `route215-central` and `veilstone`, and writes
`cobble-badge.ppm`. The fifth also accepts `cobble-badge`, `warehouse`,
`valor-lakefront` and `pastoria`, and writes `fen-badge.ppm`. The sixth also accepts
`fen-badge`, `great-marsh`, `route213`, `secretpotion`, `psyduck`, `celestic`, `surf`
and `canalave`, and writes `mine-badge.ppm`. The seventh also accepts `mine-badge`,
`library`, `lake-valor`, `lake-verity`, `mt-coronet`, `acuity` and `snowpoint`, and
writes `icicle-badge.ppm`. The eighth also accepts the checkpoints listed above
from `icicle-badge` through `lighthouse` and writes `beacon-badge.ppm`.

```sh
python3 tools/autoplay/third_gym.py --build build_linux \
  --visible --output /tmp/platinum-third-gym
# Focus on the new stage with an ordinary second-gym checkpoint:
python3 tools/autoplay/third_gym.py --build build_linux \
  --checkpoint /tmp/platinum-second-gym/checkpoint-forest-badge.bin \
  --start-after forest-badge --output /tmp/platinum-third-gym-rerun
```

```sh
python3 tools/autoplay/fourth_gym.py --build build_linux \
  --checkpoint /tmp/platinum-third-gym/checkpoint-relic-badge.bin \
  --start-after relic-badge --output /tmp/platinum-fourth-gym-rerun
python3 tools/autoplay/fifth_gym.py --build build_linux \
  --checkpoint /tmp/platinum-fourth-gym/checkpoint-cobble-badge.bin \
  --start-after cobble-badge --output /tmp/platinum-fifth-gym-rerun
python3 tools/autoplay/sixth_gym.py --build build_linux \
  --checkpoint /tmp/platinum-fifth-gym/checkpoint-fen-badge.bin \
  --start-after fen-badge --output /tmp/platinum-sixth-gym-rerun
python3 tools/autoplay/seventh_gym.py --build build_linux \
  --checkpoint /tmp/platinum-sixth-gym/checkpoint-mine-badge.bin \
  --start-after mine-badge --output /tmp/platinum-seventh-gym-rerun
```

A checkpoint run records `fresh_start: false`; it cannot establish that the
complete fresh-start route passed. The full acceptance run must start without
a checkpoint and reach the badge in one continuous playthrough. Its final
restart is solely the save/reload verification.

Run focused controller checks with:

```sh
python3 -m unittest discover -s tools/autoplay -p 'test_*.py' -v
# Or, with the test build configured:
python3 subprojects/meson-1.12.0/meson.py test -C build_linux --suite autoplay
```

These check move legality, immunity and type handling, knockout reliability,
collision/NPC detours, learned blocked edges, dialogue stall/loop bounds, double
battle targeting, deferred save scenes, badge persistence checks, and isolation
of player saves and assets. Passing them does not substitute for the actual game playthrough.
