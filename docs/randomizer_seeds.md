# Randomizer seeds and world codes

Every save has a seed that decides what its randomizers pick: starters, wild Pokémon, trainers' Pokémon and the gym
leaders' order. A **world code** (`1FY0-8SVZ-VGSS`) holds the seed and the rules that shape the world, so a friend can
play the same one.

## On the setup screen

| Seed | World |
| --- | --- |
| Random | A new one. With the Randomizer on, **World code** shows its code; A rolls another |
| Daily | The same for everyone on a day, changing at midnight UTC: all four randomizers, no level cap, no Nuzlocke |
| From code | A shared one. A code in the clipboard is taken over right away; A on **World code** edits it by hand |

Y on **World code** shows the world's starters. While editing: Up/Down change a digit, Left/Right move, Y pastes, A is
done, B cancels. A typo is caught by the code's check digits. Codes have no I, L, O or U.

The daily world and a code set the rows in gray. Rules stays each player's own.

## What a code holds

- the seed and the generator version
- which of the four randomizers are on
- `missingWildSpecies`, which decides what some wild slots hold before they are randomized
- the level cap (`expCap`)
- Nuzlocke mode and the dupes clause

Every other gameplay option is up to each player. A run started from a code or the daily world can't change
`missingWildSpecies` and `expCap` in **Tab → Gameplay** later.

Two runs of one code have the same world, not the same luck: encounter rolls, IVs, natures, critical hits, swarms and
other daily events differ.

## In a loaded game

**Tab → Gameplay** shows a randomized run's code with a **Copy** button. **Write spoiler log** saves
`save1.bin.spoiler.txt` next to the save: starters, gym leaders, wild Pokémon by location and the full species list.

## In the run file

```ini
[Run]
seed=18472951
generatorVersion=1
shared=true
```

`shared` marks a run started from a code or the daily world. Saves from before seeds used the trainer ID. They get it as
their seed when loaded, written with the next save, so their world stays the same and can be shared too.

A damaged seed or an unknown version would give another world. Then the save plays with the default rules and without
randomizers, and the file is left alone, as for any [run file that can't be read](gameplay_config.md#saves-without-a-run-file).
Older versions of the game don't know `[Run]` and drop it when they save.

## Changing a randomizer

A seed has to keep giving the same world. That takes in the generated tables (`wild_randomizer_data.h`), not only the
code: base stats, evolutions and the early encounter slots all matter. `test_world_seed.py` compares the worlds of some
seeds with recorded hashes. If it fails, either undo the change, or:

1. raise `WORLD_GENERATOR_VERSION` in [`world_seed.h`](../include/port/gameplay/world_seed.h)
2. keep the old code and tables, and use them for runs whose `generatorVersion` is older
3. add hashes for the new version next to the old ones

The version is a code's first digit and goes up to 31. A code from a newer version is refused with a message.

```sh
python3 tools/scripts/test_world_seed.py --build build_linux
# Replay a world from a bug report with the story bot
python3 tools/autoplay/first_gym.py --setup code=1FY0-8SVZ-VGSS --output build_linux/autoplay-runs/world
```
