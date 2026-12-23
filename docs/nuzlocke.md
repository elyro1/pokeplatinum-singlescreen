# New-game setup and Nuzlocke mode

## The setup screen

Choosing **New Game** on an empty slot opens a setup screen before Professor Rowan's intro. It uses the game's own
windows and works with a controller: Up/Down pick a row, Left/Right (or A) change it, A on **Start** or the Start
button begins, B goes back to the main menu.

| Row | Values | Effect |
| --- | --- | --- |
| Rules | Single-screen mod / Classic Platinum | The other gameplay options, from [gameplay_config.md](gameplay_config.md) |
| Randomizer | Off / On | Randomizes wild Pokémon, starters and trainers, and shuffles Gym Leaders |
| Level cap | None / Hard / Soft | `expCap` |
| Mode | Normal / Nuzlocke | The rules below |
| Dupes clause | On / Off | Only shown for a Nuzlocke |
| Seed | Random / Daily / From code | Which randomized world to play, see [randomizer_seeds.md](randomizer_seeds.md) |
| World code | | The code that shares this world |

Rules starts at Single-screen mod, the Randomizer at Off and the level cap at None (or at a ROM hack's
[code defaults](gameplay_config.md#fixed-defaults-for-rom-hacks)). The chosen rules belong to the new save from then on.
**Tab → Gameplay** can change them later, except the randomizers. Nuzlocke mode and the dupes clause can only be
chosen here.

## Run files

Each save has a run file next to it: `save1.bin.run.ini` for `save1.bin`. The save itself is never changed, so it
stays DS-compatible. The run file holds:

- `[Run]`: the randomizers' [seed](randomizer_seeds.md#in-the-run-file).
- `[Gameplay]`: every gameplay option, in the [run file format](gameplay_config.md#run-file-format).
- `[Nuzlocke]`: `enabled`, `dupes`, `state` (`active` or `failed`) and `ballsObtained`.
- `[Areas]`: one line per used area, by location name ID: `20=caught:399` or `50=failed`.
- `[Dead]`: `personality-OT ID` (both hex) of each Pokémon that fainted (`fainted`) or was an ineligible gift (`ineligible`).
- `[Roamers]`: Raikou, Entei, Suicune, Latias and Latios ([`extraRoamers`](gameplay_config.md#boolean-options)) by species ID:
  `243=roaming:route:IVs:personality:level:HP:status` (IVs and personality in hex), or `caught`, `defeated` (until the next
  League win) or `reset` (Oak sends it out again). A line that can't be read counts as `reset`.
- `[Scenes]`: `snorlax=caught` or `defeated` (until the next League win) for the [Snorlax](living_world.md#snorlax) on Route 213.
- `[RegisteredItems]`: item IDs on Y besides the one in the save, in order ([`multipleRegisteredItems`](gameplay_config.md#boolean-options)).

The game writes the run file whenever it writes the save, and only then: quitting without saving rolls both back
together. Autosave archives get their own run file (`autosave/save1.bin.<time>.bak.run.ini`). Copy it along when
restoring an archive or moving a save. Deleting a save from the title screen deletes its run file.

A save without a run file plays with the default rules and gets one on its next in-game save, see
[gameplay_config.md](gameplay_config.md#saves-without-a-run-file). The main menu tags a Nuzlocke slot with
"Nuzlocke" (or "Nuzlocke: failed").

## Nuzlocke rules

**Areas.** An area is a location name, so all of Mt. Coronet is one area, and so are both halves of Route 205.

**First encounters** count once the bag first holds a Poké Ball (after the Route 202 catching tutorial); deaths count
from the start. The first wild battle in an area decides it: walking, Surf, fishing, Honey Trees, the Great Marsh,
the Trophy Garden, static encounters and roamers all count.

- A catch marks the area caught. In a double battle beside a partner, either Pokémon may be caught.
- A knockout, fleeing (either side), Roar or Teleport, or a failed catch followed by any of these mark it failed.
- In a used area, wild battles still happen, but the Bag refuses Poké Balls ("You can't catch this one!") and a Safari
  Ball's Pokémon always breaks free.

**Gifts** count like catches, with no gift clause. In an open area, a gift or egg uses the area up. In a used area it is
still handed over, so scripts go on, but it is ineligible and goes to the Graveyard. Day-Care eggs count for Solaceon
Town, where they are handed over. The starter comes before the first Poké Balls, so it never counts.
Pokémon from the BP shop and the Frontier Brains don't count either.

**Dupes clause.** In an open area, a wild encounter of an evolution line the player already owns (party or PC) or
caught in an area is rolled again with the normal slot rates, up to 16 times; then it stands. Static encounters and
gifts are never rolled again.

**Death.** A party Pokémon that faints in battle, or from poison in the field, is moved to the last PC box, renamed
"Graveyard" (the first box with room when it is full). One party member always stays. The PC refuses to withdraw,
move or shift dead Pokémon; releasing them works.

**HMs.** When no party member knows or could learn an HM you own, any of them can use it
([`nuzlockeHMFallback`](gameplay_config.md#boolean-options)), so few catches can't block the story.

**Whiteout.** Losing every party Pokémon ends the run: a "Nuzlocke failed" page comes before the usual blackout
message, the run file records `state=failed`, and the save plays on with the Nuzlocke rules off.

**Overworld encounters** (the visible wild Pokémon setting): while an area's first encounter is still open, its spawns
show only as a spot that stays put and keeps moving: shaking grass (like the Poké Radar), a ring on water, a dust puff
on cave floors and other ground. The Pokémon is rolled when the player steps onto it. Once the area is used, real
sprites come back.

**Pokétch.** The route encounters app shows the current area at the bottom (`FIRST: OPEN`, `CAUGHT: STARLY`,
`FIRST: FAILED`, `FIRST: NO BALLS YET` or `NUZLOCKE FAILED`) and the number of dead Pokémon.

## Testing

- `python3 tools/scripts/test_nuzlocke.py --build build_linux`: run file round trip and sessions, the area state for
  every battle result, the dupes clause, the Graveyard box, the setup screen's config, and the area grouping.
- Scene runs take a run file with `--run-file nuzlocke` (a Nuzlocke run past the first Poké Balls) or a path, plus
  `--run Section.key=value` entries, e.g. `--run Areas.20=failed`. The state dumps have a `run` object. See
  [scene_runs.md](scene_runs.md).

```sh
# Used area: the Bag refuses balls (Route 205 South is area 20)
python3 tools/scripts/scene.py --run Areas.20=failed --map 347:208:624 --wild 399:5 \
  --key battle_menu+10:right --key battle_menu+30:a --key battle_menu+90:right --key battle_menu+110:a \
  --key battle_menu+150:a --key battle_menu+190:a --shot blocked=battle_menu+260
# Whiteout: aasave1.bin has one Pokémon; the walk kind whites out on a loss
python3 tools/scripts/scene.py --save aasave1.bin --run-file nuzlocke --wild 382:100 --env PLATINUM_DEBUG_WILD_KIND=walk \
  --key battle_menu+10:a --key battle.menu=11+10:a --shot failed="text~NUZLOCKE FAILED+60"
# Placeholder spawns need random encounters on (scene runs turn them off)
python3 tools/scripts/scene.py --run-file nuzlocke --set prj.Cheats.DisableRandomEncounters=false \
  --map 347:214:629 --clock 14:00 --wide --shot open=field+400
```
