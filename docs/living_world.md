# Living world

Visible wild Pokémon have moods and bedtimes. The settings are in **Tab → General**, next to **Overworld encounters**,
which they need (and so the BW2 sprites):

| Setting | `sim_config_prj.ini` `[General]` | Default | Effect |
| --- | --- | --- | --- |
| Living world | `LivingWorld` | `true` | They sleep, flee and react to you. Off: they only wander |
| Wild Pokémon chase you | `WildPokemonChase` | `true` | Aggressive ones run at you |

## Behaviour

- **Sleep.** Most species sleep at night, nocturnal ones by day (until dusk). About a quarter of each stays up. Water,
  Rock, Steel and Ice types keep no hours, and in caves only the sleepy species (Abra, Slakoth, Snorlax...) sleep.
  Insomnia and Vital Spirit keep a Pokémon awake. Running or cycling within 4 tiles can wake a sleeper, and so does
  pressing A in front of it. Walk into one that is asleep and it starts the battle asleep for 2–4 turns; not if you ran.
- **Timid** species show "!" and run for cover. They notice a runner from 5 tiles away, a walker from 2, and never
  someone standing still. A cornered one gives in.
- **Aggressive** species show "!", cry and chase you, at walking speed. They see you from 5 tiles in front of them, 2
  elsewhere. They give up when you are more than 9 tiles away, after 10 seconds, or sooner when something blocks them.
  At most two chase at a time. None chase on Routes 201 and 202, at Lake Verity, in the Great Marsh's Safari Game,
  during a Repel, or when your lead is 10 or more levels stronger.
- Shiny Pokémon and roamers are always calm.

Wild Pokémon also stay where they are when you open the Bag or another full-screen menu, fish, or return from a battle;
only the one you fought is gone. After a battle nothing bothers you for two seconds. This doesn't depend on the settings.

In a Nuzlocke run, an area's hidden first encounter doesn't move or react. Nothing here is written to the save.

## Changing a species

Edit the lists in `tools/scripts/gen_wild_behavior.py` and run it. It writes `src/port/gameplay/wild_behavior_data.h`;
`tools/scripts/test_wild_behavior.py` checks that the two match. Ranges and hours are in
`src/port/gameplay/wild_behavior.c`, the states in `src/overworld_encounters.c`.

## Testing

`PLATINUM_DEBUG_VISIBLE_WILD=<species>:<level>` makes every spawn that Pokémon. State dumps list them in `field.wild`
([scene runs](scene_runs.md#what-a-state-dump-holds)). With a save that has a party around level 26:

```sh
# Bidoof asleep on Route 205, then a Luxio that chases
python3 tools/scripts/scene.py --map 347:217:628 --wide --clock 23:00 --set prj.Cheats.DisableRandomEncounters=false \
  --env PLATINUM_DEBUG_VISIBLE_WILD=399:5 --shot field+360
python3 tools/scripts/scene.py --map 347:217:628 --wide --clock 14:00 --set prj.Cheats.DisableRandomEncounters=false \
  --env PLATINUM_DEBUG_VISIBLE_WILD=404:50 --shot field+223 --shot battle_menu
```

The gym autoplay runner turns `LivingWorld` off, since a chase would interrupt its routes.
