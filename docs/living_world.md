# Living world

Visible wild Pokémon have moods and bedtimes, live in herds and drink at the water, and birds cross the sky. The settings are in **Tab → General**, next to **Overworld encounters**,
which they need (and so the BW2 sprites):

| Setting | `sim_config_prj.ini` `[General]` | Default | Effect |
| --- | --- | --- | --- |
| Living world | `LivingWorld` | `true` | They sleep, flee, form herds and swim near the shore. Off: they only wander |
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
- Only a chasing Pokémon walks into you. The others go around.

## Herds and water

- **Herds** of 3–5 follow a leader, often an evolved form from the same route (a Bibarel with its Bidoof). They keep the same
  hours, and what startles one startles all: timid herds run off, calm ones scatter a few steps, also when you battle one
  of them. Species that live alone never form herds, and there are none in caves, the Safari Game or with a partner.
- **Where** a herd lives follows from the world seed, the area (16×16 tiles) and the time in two-hour blocks. Come back
  and it is still there, with new individuals, unless you scared it off. Each species comes from the zone's own encounter table
  by its usual odds, so randomizers, swarms and time of day apply.
- **Drinking.** About half of the herds live by a river or pond if their area has one. They line up at its edge and drink. Loners
  go for a drink too. Nobody drinks from the sea.
- **Swimmers.** Surf species are visible from the shore, and land Pokémon while you surf. Neither leaves its side.
  Pressing A at a swimmer from the shore still offers to surf.
- **How many.** Everything counts towards **Overworld encounter count** (Tab → Developer, default 8). Herds take at most half of it each and five eighths
  together, so below 6 there are none.

Wild Pokémon also stay where they are when you open the Bag or another full-screen menu, fish, or return from a battle;
only the one you fought is gone. After a battle nothing bothers you for two seconds. This doesn't depend on the settings.

In a Nuzlocke run, an area's hidden first encounter doesn't move or react. Nothing here is written to the save.

## Birds

Scenery: they can't be battled, and nothing depends on them. They need **Living world**, with what that needs, and
**Environmental details** (Tab → Graphics).

- **Overhead.** Every minute or so a flock crosses the view, with its shadow on the land or water when the sun is out and **Character cast shadows** is on.
  Staravia, often behind a Staraptor, fly by day, Swablu now and then, Wingull and Pelipper at the coast, Drifblim at dawn and dusk, Zubat and Noctowl
  at night.
- **On the ground.** Groups of Starly peck at open, level ground, more often in towns; Murkrow at dusk and at night.
  They take off when a runner comes within 5 tiles, a walker within 3, or anybody else gets close.
  Stand still nearby and they stay. A place they left stays empty until you have been far away or the two-hour block ends.
- None fly in rain, snow, sandstorms or fog, or under a forest canopy.

The kinds, hours and rates are at the top of `src/port/visuals/field_birds.c`.

## Changing a species

Edit the lists in `tools/scripts/gen_wild_behavior.py` and run it. It writes `src/port/gameplay/wild_behavior_data.h`;
`tools/scripts/test_wild_behavior.py` checks that the two match. Ranges and hours are in
`src/port/gameplay/wild_behavior.c`, where herds live in
`src/port/gameplay/wild_herds.c`, the states in `src/overworld_encounters.c`.

## Testing

`PLATINUM_DEBUG_VISIBLE_WILD=<species>:<level>` makes every spawn that Pokémon. State dumps list them in `field.wild`
([scene runs](scene_runs.md#what-a-state-dump-holds)). With a save that has a party around level 26:

```sh
# Bidoof asleep on Route 205, then a Luxio that chases
python3 tools/scripts/scene.py --map 347:217:628 --wide --clock 23:00 --set prj.Cheats.DisableRandomEncounters=false \
  --env PLATINUM_DEBUG_VISIBLE_WILD=399:5 --shot field+360
python3 tools/scripts/scene.py --map 347:217:628 --wide --clock 14:00 --set prj.Cheats.DisableRandomEncounters=false \
  --env PLATINUM_DEBUG_VISIBLE_WILD=404:50 --shot field+223 --shot battle_menu
# Staravia cross every 14 seconds; Starly peck on the path to the left
python3 tools/scripts/scene.py --map 342:138:850 --wide --clock 12:00 --env PLATINUM_DEBUG_BIRDS=397 --shot field+150
# Route 205 North: a pond with swimmers and usually a herd; other hours give other herds
python3 tools/scripts/scene.py --map 349:272:524 --wide --clock 10:30 --set prj.Cheats.DisableRandomEncounters=false --shot field+400
```

The gym autoplay runner turns `LivingWorld` off, since a chase would interrupt its routes.
