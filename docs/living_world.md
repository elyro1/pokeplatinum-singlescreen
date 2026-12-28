# Living world

Visible wild Pokémon have moods and bedtimes, live in herds and drink at the water. Some come with the season or the weather. Rare ones leave tracks, a Snorlax sleeps on
a beach, birds cross the sky, townspeople keep hours, travellers walk the roads, and the weather drifts across the region. The settings are in **Tab → General**, next to **Overworld encounters**,
which the first two need (and so the BW2 sprites):

| Setting | `sim_config_prj.ini` `[General]` | Default | Effect |
| --- | --- | --- | --- |
| Living world | `LivingWorld` | `true` | They sleep, flee, form herds, swim near the shore and leave tracks, visitors come, and Snorlax is there. Off: they only wander |
| Wild Pokémon chase you | `WildPokemonChase` | `true` | Aggressive ones run at you |
| Towns sleep at night | `TownNights` | `true` | Townspeople go home in the evening, and houses go dark |
| Townspeople walk about | `TownRoutines` | `true` | They meet elsewhere in town in the mornings and evenings, and walk there and home |
| Travellers on the roads | `Travellers` | `true` | People walk from town to town |
| Traveller battles | `TravellerBattles` | `true` | Some of them ask for a battle |
| Moving weather | `MovingWeather` | `true` | Rain, snow, thunderstorms and fog cross Sinnoh, and the Pokétch forecasts them |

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

## Visitors

The season and the weather bring Pokémon that aren't in a route's table: Hoppip in spring, Volbeat on summer nights,
Teddiursa in autumn, Swinub in winter; Lotad and Castform in rain, Electrike in thunderstorms, Shuppet in fog.

- **Who.** Each outdoor route has up to two visitors for the season and one for its weather, and one on the water. They follow from the world
  seed, the route and the date, so tomorrow others come. Some only come by day or by night (18:00–4:00).
- **How many.** About one in seven on a clear route, more in special weather. They also come as herds.
- **Which form.** They have the route's levels and are evolved to match. A route's own species don't visit it.
- **Pokétch.** The last page of the wild Pokémon app, **Visitors today**, lists them, with "?" for those you haven't seen.
- **Seasons** follow the clock: spring from March, summer from June, autumn from September, winter from December.
- **Weather** is whatever it is on the route at the moment, so [moving weather](#moving-weather) brings its visitors everywhere. Without it
  the weather changes by date only on Routes 212 South, 213 and 216, at Acuity Lakefront and in Snowpoint City.
- The wild randomizer replaces them. In a Nuzlocke run they wait until the route's first encounter is over. Caves, most towns, the Great Marsh,
  the Trophy Garden and invisible encounters (steps, fishing, the Poké Radar, Sweet Scent) have none.

Species, habitats and odds are at the top of `src/port/gameplay/wild_visitors.c`.

## Tracks

Footprints in snow, sand or mud lead to a rare Pokémon, often one the route doesn't have otherwise. They fade toward the
start of the trail. The Pokémon at the end sleeps at its usual hours, never flees or wanders off, and battles like any other visible one.

| Where | Level | Species |
| --- | --- | --- |
| Route 212 South (mud) | 27 | Breloom, Lickitung, Kecleon, Tangela, Slowpoke |
| Route 213 | 27 | Sandslash, Kangaskhan, Corphish, Krabby |
| Routes 216 and 217, Acuity Lakefront | 36 | Absol, Ursaring, Stantler, Delibird, Piloswine |
| Route 222 (42), Route 224 (53) | | Kingler, Kangaskhan, Sandslash, Donphan, Persian |
| Route 228 | 53 | Marowak, Sandslash, Donphan, Kangaskhan, Gabite |

- About 30% of the areas (32×32 tiles) with enough soft ground have a trail. Like herds, they follow from the world seed, the area
  and the two-hour block. After you fought the Pokémon, its tracks lead nowhere until the block ends.
- The prints are the Pokédex's footprint art. The wild randomizer replaces the species; ones without a footprint are skipped.
- In a Nuzlocke run there are none where the first encounter is still open.

Places, species and rates are at the top of `src/port/gameplay/wild_tracks.c`; `src/port/visuals/field_tracks.c` draws them.

## Snorlax

A Snorlax (Lv. 34) sleeps in the sand of Route 213, and large footprints lead to it. Press A and choose to wake it: it fights
in its sleep, with Rest, Snore, Sleep Talk and Body Slam. It can be caught once. If you defeat it, it returns after you beat the
League; if you run or lose, it stays. The run file remembers this ([`[Scenes]`](nuzlocke.md#run-files)), not the save.
The wild randomizer replaces it, and in a Nuzlocke run it counts as the area's encounter. The scene is in `src/port/gameplay/wild_scenes.c`.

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

## Towns at night

**Towns sleep at night** needs neither the BW2 sprites nor the other settings.

- **People** go home in the evening and are back in the morning. Everyone has their own time, and it varies from day to day:

| Who | Leave | Return | Out all night |
| --- | --- | --- | --- |
| Children, prams and Pokémon out alone | 19:00–20:00 | 7:00–8:00 | none |
| Most adults | 20:00–22:00 | 6:00–7:30 | 8% |
| Guitarists, sailors, Black Belts, Ace Trainers and the like | 21:30–23:30 | 6:30–8:00 | 40% |

- They come and go where you can't see it. With **Townspeople walk about**, whoever you can see walks to a house
  door and goes in, and comes out of it in the morning. Without it, someone you are standing next to stays until you walk away.
- **Who stays.** Only people who do nothing but talk go home. Anyone who gives you something, sells, battles, blocks the
  way or belongs to the story is there at any hour, as is everyone indoors and on routes. 109 people in 17 towns keep hours.
- **Houses** put out their lights between 21:30 and 1:00 and are up again around 6:00; one in seven stays lit. Pokémon
  Centers, Poké Marts, offices and street lamps stay on, and so does your own house.

Who is out follows from the clock alone. The field part of a save lists the people on the map, as on the DS, and the port
corrects it when loading. A save made in a town at night and moved to a DS or emulator misses those people until you leave
the town and come back.

## Townspeople's day

**Townspeople walk about** gives the same 109 people places to meet. It needs neither the BW2 sprites nor the other settings.

- **Morning**, from the time they come out until 9:30–10:30, and **evening**, from 16:30–18:00 until they go home: about seven
  in ten go somewhere else in town. Two may stand and talk, one may look out over the water, others look around. Who goes
  where changes every day. The rest stay at their usual place.
- **By day** everyone is where the original game has them.
- **On the way** they walk around you and each other. Whoever finds the way blocked for three seconds walks through, so nobody can lock you in.
- **Who doesn't.** 27 people keep to their usual place and only go home at night, out of sight: groups that belong together, such as prams and the boys
  with their DS, and people who talk about what is next to them.

Like the hours, the places follow from the date and time. On the DS, someone saved elsewhere in town stands there until you leave
the town and come back.

`python3 tools/scripts/gen_town_nights.py --spots ETERNA_CITY` draws a town's meeting places. The script picks them: open ground
that people can pass on every side, away from doors, signs, script triggers and the travellers' road. People who shouldn't move are listed at
its top (`SETTLED`). `python3 tools/scripts/test_town_nights.py --at 2026-04-12T18:30` prints who is elsewhere at that time.

## Travellers

**Travellers on the roads**: people walk from town to town. It needs no other setting. With the BW2 sprites, about half bring a
Pokémon that walks behind them.

- **Roads.** Thirteen, all on foot: Twinleaf–Sandgem–Jubilife, Jubilife–Oreburgh, Jubilife–Floaroma–Eterna, Eterna–Celestic,
  Hearthome–Mt. Coronet, Hearthome–Solaceon–Veilstone, Veilstone–Pastoria, Veilstone–Sunyshore, Snowpoint–Mt. Coronet
  and Fight Area–Survival Area. Travellers use the doors, gates and caves on the way. Roads that need a bike, a boat or an HM have none.
- **Timetable.** At most one person sets out every two and a half minutes on each road and in each direction: 85% of the time from 7:00 to 18:00,
  50% around 6:00 and until 21:00, 15% at night. They stop here and there, more often by the water. Date and time alone decide who is where, so
  you can walk ahead and meet the same person again. Children and older people don't set out at night; police officers only do then.
- **Near you.** Up to four are in the world at once. The others exist only as a timetable.
- **Talk to them** for where they are going, or news: they may have seen a [visitor](#visitors) on the road behind them, if **Living world** is on,
  or tell you of [bad weather](#moving-weather) behind them, ahead of them or on its way. One in three wants a [battle](#traveller-battles) instead.

Nothing is saved. Roads are at the top of `tools/scripts/gen_travellers.py`, which finds the way and writes
`src/port/gameplay/travellers_data.h`; run it after changing a route's terrain, doors or people. Who travels and how often is at the
top of `src/port/gameplay/travellers.c`, what they say in `res/text/travellers.json`. `python3 tools/scripts/test_travellers.py --at 2026-04-12T12:00`
prints where everybody is at that time.

`src/port/gameplay/people_walk.c` moves both townspeople and travellers: finding a way, steps and doors.

## Traveller battles

**Traveller battles**: about one traveller in three asks for a battle when you talk to them. It needs **Travellers on the roads**. You can say no, and nobody
challenges you from afar.

- **Regulars.** The travellers are 59 people with names. You meet the same ones again and again, each with their own six Pokémon, which join and evolve
  as you get further. The one that walks behind them is always on the team. The third is a surprise; the others fit the person.
- **Levels.** Their strongest has the level of your highest, the others lie between your party's average and that. A [level cap](gameplay_config.md) holds for them too.
- **Teams** follow your Badges:

| Badges | Pokémon | |
| --- | --- | --- |
| 0 | 1–2 | |
| 1–2 | 2–3 | |
| 3–4 | 3 | Veterans get strong moves |
| 5–6 | 3–4 | Veterans bring a pseudo-legendary family, and their strongest holds a Sitrus Berry |
| 7–8 | 4–5 | Everybody has strong moves; a veteran's pseudo-legendary is the strongest |
| League beaten | 5–6 | Eleven veterans have a legendary Pokémon, which they bring on one trip in five |

- **Veterans** are the Ace Trainers, the old experts and the collectors. They also play smarter. The legendary Pokémon are birds, beasts, Regirock, Regice,
  Registeel, Latias and Latios, one owner each.
- **Winning** pays the usual prize money and one time in four an item. After that they don't battle again that day. **Losing** is a normal blackout.
- The old women among the experts only talk: the game has no battle sprite for them. While somebody accompanies you, nobody asks.
- With randomized trainers their Pokémon are mapped like every other trainer's.

Nothing is saved: the day's battles are forgotten when the game quits. `tools/scripts/gen_traveller_cast.py` has the people at its top and writes
`src/port/gameplay/traveller_cast_data.h`; `--list` prints everybody's team at three levels. Sizes and levels are in `src/port/gameplay/traveller_cast.c`; odds, moves,
held items and gifts at the top of `src/port/gameplay/traveller_battles.c`.

## Moving weather

**Moving weather**: areas of rain, snow, thunderstorms and fog cross Sinnoh from west to east. It needs no other setting.

- **Fronts.** One sets out about every three hours and takes half a day to a day to cross. Clouds surround it, and the worst is in the middle. Rain
  is most common, thunderstorms come mostly in summer, fog in autumn, snow in winter. A route is clear about 60% of the time and cloudy 18%.
- **Fog** falls at 21:00 and lifts at 10:00. The port draws it as drifting mist that you can see through; without **Weather effects** (Tab → Graphics)
  those places are merely cloudy. Route 210 keeps the original fog, which needs Defog.
- **High up** (Routes 208 and 211, Celestic Town) rain turns to snow from November to February. On Routes 226, 229 and 230 and at the Resort Area it never snows.
- **A place's own weather** stays: it always rains on Route 215 and snows on Route 216, and a front only makes it worse. Ash, sandstorms and
  blizzards never change. The five places with a weather calendar keep it, with fronts on top.
- **Left out**: the lakes, Routes 217, 227 and 228, Stark Mountain, and the islands and paths of the event Pokémon.
- **You see it change** while you are there.

It rains and hails in battle too, as in the original, with limits:

| Where | Outside | In battle |
| --- | --- | --- |
| Before the first Gym: Twinleaf to Oreburgh, Routes 201–204 South, 207 and 219 | At most plain rain or light snow | Nothing |
| West of Mt. Coronet: Floaroma to Eterna, Routes 204 North to 206 and 211 West | Anything | Rain, but no hail |
| Elsewhere | Anything | Rain and hail |

Moving fog never lowers accuracy. Weather that belongs to a place counts as it always did.

- **Townspeople** hurry home when it rains or snows hard, each after up to 75 seconds, and come back out afterwards. A few adults don't mind,
  and in Snowpoint City nobody does. This needs **Townspeople walk about**. People who never go home at night stay here too.
- **Forecast.** The Pokétch gets a **Weather** app after the retail apps: the map of Sinnoh with a mark wherever there is weather. Tap the screen, or
  press A/Left/Right in the Pokétch menu, to look 1, 2, 3, 4, 6, 9 and 12 hours ahead. At the bottom it says what the weather will be where you are.
  The app is never written to the save. The forecast is always right.

Date and time alone decide the weather, so it is the same in every save, and nothing about it is stored. The save's own weather field follows it, as on the DS.
Odds, places and limits are at the top of `src/port/gameplay/moving_weather.c`, the app is `src/applications/poketch/weather_forecast/main.c`.
`python3 tools/scripts/test_moving_weather.py --at 2026-07-12T12:00` prints the weather everywhere at that time; with `--find storm` it lists when and
where there are thunderstorms in the two weeks from then.

## Changing who keeps hours

`python3 tools/scripts/gen_town_nights.py --list` prints who stays outside and why. The script reads the towns' event and
script files and writes `src/port/gameplay/town_nights_data.h`; run it after changing a town's people. Hours are in
`src/port/gameplay/town_nights.c`, and the house models are the `home` lines of the
[light table](visual_upgrades.md#the-light-table).

## Changing a species

Edit the lists in `tools/scripts/gen_wild_behavior.py` and run it. It writes `src/port/gameplay/wild_behavior_data.h`;
`tools/scripts/test_wild_behavior.py` checks that the two match. Ranges and hours are in
`src/port/gameplay/wild_behavior.c`, where herds live in
`src/port/gameplay/wild_herds.c`, the states in `src/overworld_encounters.c`.

## Testing

**Tab → Developer → Game clock** sets the game to an exact date and time. The clock runs on from there, or stands still with **Stop the clock**,
and **Use real clock** goes back; so does quitting. The weather, people, lights and wild Pokémon follow at once. A later day also brings what a new day brings
(daily events, berry growth), and that stays in the save. Going back in time undoes nothing.

`PLATINUM_DEBUG_TRAVELLER_BATTLE=1` makes every traveller who can battle ask for one.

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
# Snorlax; its battle: stand below it at 373:671:821, face up and press A
python3 tools/scripts/scene.py --map 373:671:826 --wide --clock 14:00 --shot field+90
# Tracks in snow (PLATINUM_DEBUG_TRACKS: a trail in every area that has room), then in sand
python3 tools/scripts/scene.py --map 383:300:402 --wide --clock 14:00 --env PLATINUM_DEBUG_TRACKS=1 --shot field+90
python3 tools/scripts/scene.py --map 406:775:330 --wide --clock 14:00 --env PLATINUM_DEBUG_TRACKS=232 --shot field+90
# Visitors only, on a spring day on Route 203
python3 tools/scripts/scene.py --map 344:228:748 --wide --clock 2026-04-12T12:00 --set prj.Cheats.DisableRandomEncounters=false \
  --env PLATINUM_DEBUG_VISITORS=1 --shot field+400
# An angler and a Buizel walk into Jubilife's Pokémon Center
python3 tools/scripts/scene.py --map 3:183:779 --wide --clock 2026-04-12T09:34 --shot field+130 --shot field+230
# Two people have met in Jubilife in the evening
python3 tools/scripts/scene.py --map 3:172:757 --wide --clock 2026-04-12T18:05 --shot field+20
# A traveller on Route 209 who asks for a battle, has one Pokémon and gives an item
python3 tools/scripts/scene.py --map 356:525:724 --clock 2026-04-13T09:04 --key field+5:right:62 --key field+90:up:3 --key field+110:a --key field+200:a \
  --key field+260:a --key field+300:a --shot battle_menu
# A thunderstorm on Route 209, and the forecast app (this save has every app; from Dot Artist it is four up in the picker)
python3 tools/scripts/scene.py --map 356:560:700 --wide --clock 2026-07-12T12:00 --shot field+100
python3 tools/scripts/scene.py --save 2 --map 356:560:700 --wide --clock 2026-07-12T12:00 --key field+90:x --key field+130:down --key field+140:down \
  --key field+150:down --key field+170:a --key field+260:y --key field+330:up --key field+340:up --key field+350:up --key field+360:up \
  --key field+370:a --shot field+470
# Rain sets in after ten seconds, and people in Jubilife go home
python3 tools/scripts/scene.py --map 3:173:761 --wide --clock 14:00 --env PLATINUM_DEBUG_WEATHER=0,0,2,2,2,2 --shot field+150 --shot field+680
# Route 205 North: a pond with swimmers and usually a herd; other hours give other herds
python3 tools/scripts/scene.py --map 349:272:524 --wide --clock 10:30 --set prj.Cheats.DisableRandomEncounters=false --shot field+400
```

The gym autoplay runner turns `LivingWorld`, `TownNights`, `TownRoutines`, `Travellers` and `MovingWeather` off, since a chase would interrupt its routes and people
should be where it expects them. `tools/scripts/test_town_nights.py` checks the hours, the meeting places and that the list of people is up to date,
`tools/scripts/test_travellers.py` the same for the roads and their timetable, `tools/scripts/test_traveller_battles.py` the teams at every stage of the game, `tools/scripts/test_moving_weather.py` how often each weather comes and the limits. `PLATINUM_FIXED_CLOCK` (`--clock`) stops the clock: people walk on, but nobody new sets out.
