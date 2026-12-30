# Configuration and environment variables

## Where settings come from

| Source | What it holds |
| --- | --- |
| `sim_config.ini` | Window, screen layout, volume, frame rate, controls, DS firmware settings (libntr) |
| `sim_config_prj.ini` | The mod's features, graphics, developer options and cheats (Tab menu) |
| `saveN.bin.run.ini` | That save's gameplay rules and Nuzlocke progress, see [gameplay_config.md](gameplay_config.md) |
| `imgui.ini` | Only the positions of the settings menu's windows |
| In-game Options | Text speed, battle style and so on, stored in the save file |
| `PLATINUM_*` variables | Debug and test switches, listed below. None of them overrides an ini setting |

All files are read from the working directory. A missing `sim_config.ini` or `sim_config_prj.ini` is created with
defaults. A run file is read when its save is loaded and written when the game saves.

## The Tab menu

The Tab menu includes **General**, **Graphics**, **Speed & text**, **Controls**, **Gameplay**, **Help**,
**Cheats & tools**, **Multiplayer**, **Mods** and **Developer**. On small windows the sidebar becomes a picker. Tab closes it
again; Escape first backs out of a subpage or cancels a key binding. While the menu is open it takes all input, so
nothing reaches the game.

The panel lives in libntr (`sim_gui.cpp`); the game fills its pages through `SIM::GUI::ProjectPage` in
`src/port/gui/sim_gui_prj.cpp`. Two of its own settings are in `sim_config.ini` under `[Interface]`:

- `MenuScalePercent`: `0` follows the display scale, otherwise 100–200 in steps of 25. Internal resolution doesn't
  affect it.
- `PauseWhileOpen`: pauses game logic while the menu is open (never during multiplayer). The separate **Manual pause**
  under Developer stays on after the menu closes.

Changes apply and save at once, except the Gameplay page: its changes apply at once but are written to the save's run
file when the game saves (see [gameplay_config.md](gameplay_config.md)). After building, `test_menu_gui.py` checks every category at several window
sizes and scales, plus input capture and pause; `test_gamepad_input.py` covers controllers.

## Mistakes are reported

At startup, and for a run file when its save is loaded, the game prints a `[config]` line on stderr for each setting it
ignores, naming the file and line:

```
[config] ./sim_config_prj.ini:46: BW2BattleVisuals is ignored: it is in [Cheats] but belongs in [General]
[config] ./sim_config_prj.ini:2: [General] widescreenpokedex is ignored: names are case-sensitive, did you mean [General] WidescreenPokedex?
[config] ./sim_config_prj.ini:10: [General] GridBag=yes is ignored: expected true or false
[config] ./sim_config.ini:7: [General] MasterVolume=loud is ignored: expected a whole number
[config] save1.bin.run.ini:21: [Gameplay] shinyRolls=999 is ignored: expected a number from 0 to 100
[config] environment: PLATINUM_DEBUG_WLD is not read by the game; did you mean PLATINUM_DEBUG_WILD?
```

It also reports keys this build doesn't have (often left behind by another branch or an older version), keys set
twice (the later line wins), and lines that aren't `key=value` or `[section]`. A setting with an invalid value keeps
its default. A run file is all or nothing: after a line that isn't valid ini, the game leaves the file alone and plays
the save with the default rules.

When the game saves `sim_config.ini` or `sim_config_prj.ini` (any change in the Tab menu), it rewrites the file with
only the keys it knows, so ignored keys disappear.

## `--print-config`

```sh
./main --print-config
```

Prints every effective setting from the two ini files, then the `PLATINUM_*` variables that are set, and exits
without opening a window. It creates no files, so it is safe to run in a scratch directory. Each value says where it
came from:

```
; sim_config_prj.ini
[General]
60Fps=true                               ; sim_config_prj.ini:2
BattlePacing=Quick                       ; sim_config_prj.ini:5 (from the old BattleAnimationSpeedFix)
GridBag=true                             ; default (sim_config_prj.ini:10 has an invalid value)
BW2BattleVisuals=false                   ; default
...
```

Gameplay rules aren't listed: they belong to a save, and none is loaded.

The output is valid ini, so a section can be pasted back into its file. Warnings go to stderr as usual.

## Environment variables

None of these is needed to play. They are read when the code reaches them (some once at startup, some on every
frame), so set them before launching the game.

### Testing and reproducing bugs

| Variable | Value | Effect |
| --- | --- | --- |
| `PLATINUM_AUTOPILOT` | path | Runs a script of timed key presses and screenshots. Each line is `<frame> key <SDL key name> [hold frames]`, `<frame> shot <file.ppm>` or `<frame> quit`; `#` starts a comment and spaces in key names are written as `_` (`Left_Shift`). Lines run in file order and wait for their frame, so sort the file by frame. Default keys: z=A, x=B, c=X, v=Y, Return=Start, Right Shift=Select, q/e=L/R. [scene_runs.md](scene_runs.md) writes these scripts for you |
| `PLATINUM_STORY_TEST_FD` | file descriptor (3 or above) | Hands the controller to the gym story test runner or [scene.py](scene_runs.md) over that descriptor. Only in builds configured with `-Dautoplay_tests=true`, see [autoplay_testing.md](autoplay_testing.md) |
| `PLATINUM_TRADE_TRIAL` | set by `test_multiplayer.py` and `test_link_packets.py` | Allows the test bridge to prepare disposable parties at the Jubilife Union Room counter. |
| `PLATINUM_LINK_FUZZ` | `seed:packets per frame`, set by `test_link_packets.py` | Sends the game broken packets, as if from another player, once the test bridge asks for them. Test-bridge builds only, see [scene_runs.md](scene_runs.md) |
| `PLATINUM_ASAN_HEAP` | `1` | Takes the game's heap blocks from `malloc`, so AddressSanitizer sees every overrun and use after free. Only in `make linux-asan` builds, see [sanitizers.md](sanitizers.md) |
| `PLATINUM_INTERACTION_TRIAL` | set by `interactions.py` | Allows the test bridge to install the disposable Hearthome fixture and start the double battle and Great Marsh encounters on explicit controller requests. Only used in the isolated trial process. |
| `PLATINUM_FIXED_CLOCK` | `YYYY-MM-DDTHH:MM[:SS]`, e.g. `2026-06-01T14:00` | Freezes the game clock at that local date and time (years 2000–2099), so time of day, lighting, shadow length, the Pokétch clock and berry growth repeat between runs. An invalid value prints a `[config]` warning and uses the real clock |
| `PLATINUM_DEBUG_BIRDS` | species number | Sends a flock of it over the player every 14 seconds: 397, 398, 333, 278, 426, 41 or 164 ([living world](living_world.md)) |
| `PLATINUM_DEBUG_WILDLIFE` | species number | Select one [ambient wildlife](living_world.md#ambient-wildlife) routine and skip its rarity roll. Time, terrain, current weather and partner requirements still apply. Use 313 for Volbeat, 363 for Spheal, 334 for Altaria with Swablu or 201 for the Unown initial (A–Z). |
| `PLATINUM_DEBUG_CRASH` | `segv`, `nullcall`, `abort` or `stall`, optionally `:<frame>` (default 60) | Crashes on purpose at that main-loop frame (an invalid write, a call through a null pointer, `abort()`), or stops presenting frames for 2 s longer than the stall report waits, to test the reports in `log.txt`, see [crash_reports.md](crash_reports.md) |
| `PLATINUM_DEBUG_MAP` | `<header>:<x>:<z>` | Flies to that map and tile once the field is first shown. Lasts until the game is saved |
| `PLATINUM_DEBUG_WILD` | `<species>:<level>` | Starts a wild battle 180 field frames (3 seconds at 60 FPS) after the field is first shown |
| `PLATINUM_DEBUG_WILD_KIND` | `safari`, `palpark` or `walk` | Makes the `PLATINUM_DEBUG_WILD` battle a Safari Zone or Pal Park battle, or one as if walked into in grass, so that a loss whites out (the default scripted battle just ends) |
| `PLATINUM_DEBUG_TRAINER` | `<id>[,<id>[,<id>]]` | Starts that trainer battle instead (up to three trainer IDs, for double and tag battles). Sets the battle style to Set, so a script's presses don't answer the switch prompt |
| `PLATINUM_DEBUG_LEVEL_UP` | level, or any value | With a debug battle: puts the first party Pokémon one experience point short of that level (2–100), or of its next level, so the battle levels it up |
| `PLATINUM_DEBUG_HELD_ITEM` | item ID | With a debug battle: gives the first party Pokémon that held item (`0` takes it away) |
| `PLATINUM_DEBUG_MOVE` | move ID[,ID...] | With a debug battle: puts those moves in the first party Pokémon's move slots, from the first |
| `PLATINUM_DEBUG_STORY` | `<entry>[,<entry>...]` | Changes the loaded save once, before any `PLATINUM_DEBUG_MAP` warp: `flag:<ID>[=0]`, `var:<ID>=<value>`, `item:<ID>=<count>`, `dex:<species>` (marks it caught), `lead:<species>=<level>` (replaces the first party Pokémon), `roamer:<species>=<route>` (moves an extra roamer that is out) and `postgame` (League beaten, National Dex). IDs are numbers; `scene.py --story` takes names |
| `PLATINUM_DEBUG_BIKE` | any value | Mount the bicycle after a `PLATINUM_DEBUG_MAP` warp to a map where cycling is allowed. Use with `PLATINUM_DEBUG_WILDLIFE=193` on Route 201 to watch Yanma race you. |
| `PLATINUM_DEBUG_SURF` | species ID | Turns the first party Pokémon into that species, teaches it Surf and surfs onto the tile the player faces. Warp to a shore with `PLATINUM_DEBUG_MAP` (the player faces south); if that tile isn't water it prints the surfable tiles around the player |
| `PLATINUM_DEBUG_TRAP` | trap ID | Goes to the Underground and buries that trap (`generated/traps.txt`, counted from 0) on the free tiles around the player, so the first step sets it off. Start from a map where the Explorer Kit works |
| `PLATINUM_DEBUG_OVERWORLD_POKEMON` | count (1–32) | Spawns that many temporary overworld Pokémon around the player, mixing normal and shiny palettes. Aborts if one leaks into the save |
| `PLATINUM_DEBUG_TRACKS` | species number, or `1` | Every area with enough snow, sand or mud gets [tracks](living_world.md#tracks) of that species; `1` keeps the usual species |
| `PLATINUM_DEBUG_WEATHER` | `<weather>[,<weather>...]` | The [moving weather](living_world.md#moving-weather) everywhere it reaches, by number (`include/constants/overworld_weather.h`): 0 clear, 1 cloudy, 2–4 rain, 5–6 snow, 14 fog. Several take turns every 5 seconds |
| `PLATINUM_DEBUG_TRAVELLER_BATTLE` | `1` | Every [traveller](living_world.md#traveller-battles) who can battle asks for one |
| `PLATINUM_DEBUG_VISITORS` | `1` | Only [visitors](living_world.md#visitors) spawn, on routes and at hours that have any |
| `PLATINUM_DEBUG_VISIBLE_WILD` | `<species>:<level>[,…]` | Overrides regular visible spawns to test [behaviour](living_world.md). A list such as `405:5,399:5` alternates Luxray and Bidoof by spawn slot |
| `PLATINUM_DEBUG_FOLLOWER_TRACE` | any value | With `PLATINUM_DEBUG_OVERWORLD_POKEMON`: logs the player's and follower's positions every second |
| `PLATINUM_DEBUG_FOLLOWER_SAVE` | frame | With `PLATINUM_DEBUG_OVERWORLD_POKEMON`: saves the game once, at that field frame or later (at least frame 180), when the follower exists and the player stands still |

### BW2 battle visuals

| Variable | Value | Effect |
| --- | --- | --- |
| `PLATINUM_BWBATTLE_WEATHER` | overworld weather ID | Uses that weather instead of the map's when choosing the BW2 battle weather |
| `PLATINUM_BWBATTLE_BG` | `background[:terrain]` | Overrides the BW2 battle background (0–20) and optionally its terrain (0–19) |
| `PLATINUM_BWBATTLE_BG_CYCLE` | directory | Steps through every BW2 battle background and terrain and saves a screenshot of each to `<dir>/bgNN_tNN.ppm` |
| `PLATINUM_BWBATTLE_BG_GALLERY` | directory | Captures each BW2 battle background with a matching platform after the opening sequence |
| `PLATINUM_BWBATTLE_MOVE_CYCLE` | list such as `38,90,200-202` | Plays those moves' effects one after another once the battle waits for a command, and logs any that doesn't end. Numbers may be hex; from `0x231` on they are BW2's other effects. Always pass a short list: all moves take over 10 minutes |

### Performance and loading

| Variable | Value | Effect |
| --- | --- | --- |
| `PLATINUM_FRAME_TRACE` | path | Writes one CSV row of timings and loading counters per frame |
| `PLATINUM_GPU_TRACE` | `1` | Adds GPU timings to `PLATINUM_FRAME_TRACE` |
| `PLATINUM_CACHE_MB` | 128–1024 (default 256) | Memory budget for cached archive data; a quarter of it also caps the texture source copies |
| `PLATINUM_GPU_CACHE_MB` | 16–512 (default 64) | GPU texture cache budget |
| `PLATINUM_PREPARE_US` | 100–10000 (default 1000) | Time per frame, in microseconds, for preparing map chunks ahead of the player |
| `PLATINUM_WORLD_CODE` | `XXXX-XXXX-XXXX` | Selects that [world code](randomizer_seeds.md) on the new-game setup screen, for test runs. An invalid code is ignored |
| `PLATINUM_UPLOAD_KB` | 16–4096 (default 64) | Map data uploaded to the GPU per frame, in KiB |
| `PLATINUM_LEGACY_LOADING` | `1` | Turns off the PC loading path (resident archives, chunk preparation) and loads maps like the DS |

Out-of-range numbers fall back to the default. `test_config_check.py` checks that this list matches the code.
