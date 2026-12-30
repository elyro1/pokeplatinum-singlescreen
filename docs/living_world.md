# Living world

Visible wild Pokémon have moods and bedtimes, live in herds and drink at the water. Some come with the season or the weather. Rare ones leave tracks, a Snorlax sleeps on
a beach, birds cross the sky, townspeople keep hours, travellers walk the roads, and the weather drifts across the region.
Find the settings in **Tab → General → More features → Customize...**. **Living world** and its wild Pokémon options require **Overworld encounters** and the BW2 sprites.

| Setting | `sim_config_prj.ini` `[General]` | Default | Effect |
| --- | --- | --- | --- |
| Living world | `LivingWorld` | `true` | They sleep, flee, form herds, swim near the shore and leave tracks, visitors come, and Snorlax is there. Off: they only wander |
| Wild Pokémon habits | `WildPokemonHabits` | `true` | Species have their own ways to pass the time. A startled Abra can teleport |
| Species-specific behaviour | `WildPokemonQuirks` | `true` | Adds individual poses, trips, calls and races to wild habits and interactions |
| Wild Pokémon interactions | `WildPokemonInteractions` | `true` | Nearby pairs greet, play, spar, hunt or call to each other |
| Wild Pokémon weather reactions | `WildPokemonWeather` | `true` | Some enjoy the weather and others take shelter |
| Wild Pokémon foraging | `WildPokemonForaging` | `true` | Some look for ripe Berries or shake leaves from trees |
| Wild Pokémon chain reactions | `WildPokemonChainReactions` | `true` | Neighbours notice a commotion and can pass it on |
| Wild Pokémon territories | `WildPokemonTerritories` | `true` | Some species patrol a patch and warn intruders |
| Wild Pokémon families | `WildPokemonFamilies` | `true` | Evolved herd leaders look after their young and step in when they are threatened |
| Wild Pokémon nesting | `WildPokemonNesting` | `true` | Birds and parents gather material, build nests in tall grass and return to them |
| Wild Pokémon feeding | `WildPokemonFeeding` | `true` | Parents bring ripe Berries home and feed their young at the nest |
| Wild Pokémon environmental play | `WildPokemonEnvironmentalPlay` | `true` | Buizel splash in puddles, Ponyta roll in grass and Bug-types climb trees |
| Ambient wildlife | `AmbientWildlife` | `true` | [Scenery Pokémon](#ambient-wildlife) react to your approach and grow bolder when you stand still |
| Wild Pokémon chase you | `WildPokemonChase` | `true` | Aggressive ones run at you |
| Follower interactions | `FollowerWorld` | `true` | Your [walking partner](#follower-interactions) notices wildlife, passing partners, tracks, plants and water |
| Towns sleep at night | `TownNights` | `true` | Townspeople go home in the evening, and houses go dark |
| Townspeople walk about | `TownRoutines` | `true` | They meet elsewhere in town in the mornings and evenings, and walk there and home |
| Social interactions | `SocialInteractions` | `true` | [Personalities and greetings](#social-interactions) for townspeople and travellers |
| Local scenes | `LocalScenes` | `true` | [Pokémon and environmental effects](#local-scenes) on 10 maps |
| Vary local scenes daily | `VaryLocalScenes` | `true` | The date selects one of three variations for each place |
| Rare world events | `RareWorldEvents` | `true` | 24 [discoveries](#rare-world-events) with clues and a journal for each save |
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

## Territories

Watch a Luxio pause at the corners of its patch of grass, or a Floatzel swim back and forth along a narrow bank.
With **Wild Pokémon territories** on, lone Pokémon and herd leaders of 28 species can claim a patch.
Luxio and Floatzel patrol up to two tiles from home in each direction. Larger guards such as Luxray and
Gyarados range up to three. The route fits the local terrain. If fewer than three tiles fit, they wander as usual.
Shinies, roamers and Pokémon found by following tracks keep their usual behaviour.

- With **Wild Pokémon interactions** on, a guard can challenge another wild Pokémon within two steps
  inside its patch. It faces the intruder, cries out and shows “!”. An aggressive rival of the same or a higher
  level answers the warning and holds its ground. Others try to back away. Neither loses HP or disappears.
  The guard tolerates its herd and earlier evolutions in its own line. Both participants get 15 seconds
  before another challenge. With **Wild Pokémon chain reactions** on, neighbours can react to the alarm.
- With **Wild Pokémon chase you** on, a guard that spots you inside its patch gives you 1.2 seconds to
  leave before it starts chasing. Cross the boundary during the warning or the chase and it turns back.
  The usual rules for Repels, level differences and peaceful routes still apply. You can still walk into
  a guard to start a battle.

Guards keep patrolling with either kind of challenge switched off. Turning off territories restores
ordinary wandering and the usual chase range.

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

## Family groups

Look in the grass on Route 208 for a Bibarel with Bidoof or a Roselia with Budew. A family forms when
the leader of a herd is further along the same evolution line as its young. This uses the Pokémon that
already live there. The encounter table, levels, herd size and chance of finding an evolved Pokémon stay the same.

- A parent pauses and looks back when a youngster falls behind. The young hurry to catch up.
  With **Wild Pokémon interactions** on, a parent can call a straggler over, bow and get a hop in reply.
  The parent gives other youngsters a turn before calling the same one again.
- With interactions on, a nearby parent can interrupt a hunt or territorial challenge. The youngster
  tries to move away, the parent steps in and cries out, and the intruder tries to back off.
  With **Wild Pokémon chain reactions** on, siblings can answer a call and neighbours can notice the alarm.
- Walk within two steps of a youngster, or run or cycle within five, and the parent can move between
  you and the youngster. A “!” marks its warning. It then turns back to check on the youngster.
  A Repel prevents this reaction. The warning itself cannot start a battle or turn a calm parent into a chaser.
  Normal contact and the **Wild Pokémon chase you** rules still apply.

The parent must be awake, nearby and free to help. A parent can intervene once every eight seconds.
Shinies, roamers, tracked Pokémon and hidden encounters keep their usual behaviour.
Switch off **Wild Pokémon families** to keep ordinary herd behaviour.

## Nesting

Watch a Staravia in tall grass for a few seconds. It can pick a spot, step out to gather twigs
and carry them back. Three deliveries build up a loose pile, a woven base and a lined nest.
If heavy rain sends the builder to shelter, it can pick up where it left off once the weather clears.
After a short rest the builder goes out again to wander, patrol or forage. It comes back to the
same spot to rest and tries to get home at bedtime. If you block the way, it can try again later.

Starly, Pidgey, Spearow, Taillow, Wingull, Hoothoot, Murkrow, Chatot, Swablu and their evolutions
can nest on their own. With **Wild Pokémon families** on, a Bibarel raising Bidoof also gathers
twigs. Other parents, like Luxio raising Shinx, weave grass instead.

Once the first bundle is down, the young stay close to the nest while their parent goes out.
Walking within two steps of a nest with young nearby can draw a warning, even if the young
are farther away. With **Wild Pokémon interactions** on, the parent can also step in when
a hunter or an aggressive wild Pokémon approaches the nest. The usual [family rules](#family-groups)
for Repels, warnings and battles apply.

Up to two nests can share an outdoor map, at least five steps apart. Gathering leaves the grass
and Berry plants intact. You can walk over a nest. Nests disappear with their builders and
aren't saved. Switch off **Wild Pokémon nesting** to let young follow their parents as usual.

## Feeding

Look for a family nesting near ripe Berry plants, such as those on Route 221. Once the nest is
finished, a parent with young nearby can go looking for food. Even species that don't normally
forage can make this trip. The parent shakes a Berry loose, picks it up and carries it back to
the nest. The Berry matches the plant and **you keep the full harvest**.

The parent calls a youngster over and offers it the Berry. Watch for the youngster to lean in
and hop after eating. Siblings take turns, skipping any that are busy or too far away. The parent
waits at least 24 seconds before setting out for the next meal.

The parent needs a clear path to a ripe plant within six walking steps. An empty plot or an
ordinary tree can't supply a meal. If the plant is picked before the parent takes the Berry,
it heads home empty-handed. A threat can interrupt feeding so the parent can protect the young.

**Wild Pokémon feeding** needs **Wild Pokémon families**, **Wild Pokémon nesting**,
**Wild Pokémon foraging** and **Wild Pokémon interactions**. Switching off feeding alone leaves
ordinary foraging and family behaviour in place.

## Habits and interactions

Stand still near a patch of grass and watch for a few seconds. **Wild Pokémon habits** gives 60 species something to do between steps.
Ponyta and Bidoof graze, Starly peck, Swinub dig, Buneary hop, Pachirisu dart back and forth, Machop train and Budew spin.
Psyduck looks around in confusion, Nosepass turns north and Buizel splashes in water but dashes about on land.
There's also **Abra**. Startle one and it can teleport two to four tiles farther away in the same patch. It's still the same Abra.
If there isn't room, it flees as usual.

**Wild Pokémon interactions** works independently of habits. Two idle neighbours on the same route, both on land or both on water,
can take a break together. Buizel can also race a swimmer across the shoreline. Only one pair does this at a time.

- Most approach and exchange bows. Young Shinx, Buneary and several other families play tag and swap who's chasing.
- Machop and their relatives spar. Some pairs give chase, like Starly after Wurmple or Sneasel after Swinub.
  Neither Pokémon gets hurt or disappears, and the chase can't start a battle between them.
- Kricketot and Hoothoot families answer each other's cries from dusk until morning. Chatot can imitate another species' cry.

They still notice you. Approaching, talking to one or starting a battle can break up a pair. Shinies, roamers, Pokémon at the
end of tracks and hidden Nuzlocke encounters keep their usual behaviour. These activities use the Pokémon already present.

## Follower interactions

Turn on **Pokémon follower** in **Tab → General**, then **Follower interactions** under **More features → Customize...**. Both need the optional Black 2 or White 2
walking sprites. After leaving a building, take a step to let your partner out. Stop for a moment and watch where it looks.

- With **Living world** and **Overworld encounters**, a friendly wild Pokémon may bow back. Relatives trade smiles
  and copy each other's hops. Try walking a Shinx on Route 203. Bring a Luxray instead and a wild Shinx may follow
  for up to two steps within its patch. It keeps clear of the trainer and can still be startled.
- Your partner turns towards nearby wild cries and looks nervous around aggressive species and natural predators.
  It points along fresh [tracks](#tracks) with a hop and an exclamation mark. Shinies, roamers, tracked Pokémon
  and hidden first encounters in a Nuzlocke keep their usual behaviour.
- With **Travellers on the roads**, your partner bows to a passing trainer's Pokémon. The other Pokémon hops
  back without stopping its journey.
- Stand beside ripe Berries, Floaroma flowers or water for a few seconds. Your partner inspects the plant or
  dips its head at the bank. You keep the whole harvest. After about 20 seconds at rest your partner can doze off.

Walking away ends the interaction. Your partner may glance back as it follows. You can still press A to talk to it.
These reactions never start a battle or change your party's status. Nothing is saved. Traveller greetings, plants,
water and naps work with overworld encounters off.

## Species-specific behaviour

Leave **Wild Pokémon habits** on for individual routines and **Wild Pokémon interactions** on for meetings.
**Species-specific behaviour** adds the following to those settings. Switching it off keeps the original habits,
including Abra’s teleport, and the original close-range meetings. It doesn't add encounters, change their levels
or give out items.

| Pokémon | What to watch for |
| --- | --- |
| Abra | An awake Abra startled by your approach can vanish and reappear two to four tiles away. Follow the rustling grass. |
| Psyduck | Pauses mid-walk, holds its head in both hands and rocks in confusion. |
| Sudowoodo | Stands like a tree until you get close. With weather reactions on it bolts when the rain comes. |
| Geodude | Blends in on rocky floors and beside cliffs and boulders. Walk close, run past or press A to disturb it. |
| Pachirisu | Darts to a tree, looks for a second trunk and sometimes runs back along the same path. |
| Machop | Walks up to a rock for training drills. Two nearby Machop can challenge each other to a spar. |
| Kricketot | Listen between 5 and 8 pm. At dusk a duet can carry up to six tiles. |
| Chatot | Repeats another Pokémon’s cry. With chain reactions on it can also echo a call it overhears. |
| Gastly | Fades and floats on a six-second cycle. It becomes fully visible up close and stays encounterable throughout. |
| Magnemite | Drifts toward the Windworks, Ironworks or nearby street lights. During thunderstorms a group can gather away from buildings too. |
| Clefairy | On clear nights around Mt. Coronet, neighbours come together, turn in a circle and hop under pink stars. This includes encounters inside the mountain. |
| Delibird | In the snow, a little red parcel bounces out and sinks into the snow. |
| Swinub | Snuffles along the ground, digs and kicks up a shower of powder. Watch the grass on Route 217. |
| Buizel | Runs up to a freshwater bank while a swimmer comes to meet it. They race side by side for up to four tiles and go home. |

Gatherings need both habits and interactions. The weather switch controls reactions to falling rain, thunder
and snow. Snowfields still count in clear weather. A race needs room for at least two steps in both lanes.
If you stand in the way the pair stops. Neither crosses the bank.

Other species have their own routines too.

- **At dusk and at night** Kricketune conducts a call, Volbeat flashes and Houndour turns north to howl.
- **In the air** Combee traces a figure eight, Drifloon rises and drifts back down, Bronzor turns edge-on,
  Chingling swings like a bell and Zubat circles and calls before darting away.
- **By the water** Magikarp flops onto each side, Wooper sways and Croagunk puffs up before croaking.
- **On land** Buneary listens and thumps its feet, Bidoof gnaws, Spinda staggers, Zigzagoon changes direction
  in mid-dash and Meditite levitates. Shuckle draws in, Pikachu shakes off sparks, Mime Jr. feels for an invisible
  wall and Gible lunges and snaps.

## Environmental play

Stand still outdoors near a patch of grass. One idle wild Pokémon at a time can take a short break to play.

- **Buizel and Floatzel** walk into a nearby puddle and hop three times, sending out ripples and droplets.
  The pools on Route 212 South work in clear weather too. With **Weather effects** on, rain can also
  fill hollows on paths. Buizel leave when the water dries up.
- **Ponyta and Rapidash** roll onto their backs in tall grass, rock from side to side and get to their feet.
- **Bug-types** walk up to a tree, climb into the branches and shake loose a few leaves before climbing down.
  Look for them in Eterna Forest or along the tree line on Route 203. They keep their place on the walkable
  tile beside the trunk.

Pokémon look for a clear path within six steps and head back to their patch afterwards. They can still
notice you or break off to seek shelter. With **Wild Pokémon chain reactions** on, neighbours turn to watch
and nearby swimmers can splash back. You can switch play off independently of habits, foraging and pair interactions.

## Chain reactions

On Route 203, watch the Shinx around a pair playing tag. One turns to watch and hops, then another
farther away can pick up the game. With **Wild Pokémon chain reactions** on, an event can draw up to
two direct witnesses. The first can draw one more Pokémon within four tiles. The chain stops there.
Each witness waits a moment before reacting and gets five seconds between invitations.

- A shaking tree or falling Berry can draw a forager up to two steps closer. The rustle as it searches
  can make another neighbour turn to look. You still get the full harvest.
- Gathering twigs or grass for a nest can catch the attention of neighbours up to four steps away.
- Young relatives and herd mates can join in play. Relatives and Chatot may answer a call.
  Swimmers can splash back while onlookers on shore turn to watch.
- When a wild Pokémon spots you or flees a hunter, timid neighbours may hop and back away.
  Bolder ones stand their ground. Nearby Pokémon can also react when you return from a visible wild battle.
  These reactions don't start chases or make wild Pokémon disappear.
- With **Wild Pokémon weather reactions** on, a thunderclap can make a Pokémon duck, even under cover.
  Pokémon that enjoy lightning keep playing.

Only nearby, visible Pokémon on the same map and level can respond. The longest range is seven tiles.
They finish a step before turning and stay in their own habitat. Sleep, shelter, player contact, shinies,
roamers, tracked Pokémon and hidden Nuzlocke encounters keep their usual rules.
Turning off chain reactions leaves the original habits, meetings, foraging and weather reactions available.

## Weather reactions and shelter

Look along the tree line on Route 203 during a shower. A timid Starly might already be sheltering while Bidoof
still grazes nearby. On routes with thunderstorms, watch for Shinx hopping and darting about as thunder rolls in.

**Wild Pokémon weather reactions** follows the weather you see outdoors, including a route's own weather with **Moving weather**
off. It works independently of habits and interactions.

- **Rain.** Water types play in the grass or splash as they swim. Grass types turn north and soak up the rain.
  Swift Swim, Rain Dish, Hydration and Dry Skin also make rain welcome. Electric types and Pokémon with Lightning Rod,
  Volt Absorb or Motor Drive get excited in thunderstorms.
- **Snow and hail.** Ice types and Pokémon with Snow Cloak or Ice Body hop and turn in the snow.
- **Sandstorms.** Ground, Rock and Steel types and Pokémon with Sand Veil go about their day.
- **Fog.** Timid Pokémon pause and look around.

Timid Pokémon and Fire types seek cover even in light rain. Heavy rain, thunder, heavy snow, blizzards, hail and
sandstorms send other land Pokémon looking for shelter too, unless the conditions suit them. They walk up to six steps
within their patch to a free spot beside a tree or cliff, face out and wait there. Without a clear path they duck in
place and try again later. When the weather eases they head back. Swimmers stay in the water.

You can still approach or startle a sheltered Pokémon. Sleep, shinies, roamers, tracks and hidden Nuzlocke encounters
keep their usual rules.

## Foraging and tree shaking

Watch the grass by the Berry plants on Route 221. A Starly or Buneary may hop up to a ripe plant,
shake a Berry loose and nibble it before heading back. The Berry matches the plant. **You still get the full harvest.**
Empty plots and growing plants are left alone.

When there's no ripe fruit within reach, Aipom, Bidoof, Heracross, Munchlax, Pachirisu, Pinsir, Teddiursa, Tropius
and their evolutions may shake an ordinary tree instead. Look for the branches to sway and leaves to flutter down.
Honey Trees keep their usual encounters.

One Pokémon forages at a time. It walks up to six steps, sometimes crossing bare ground to reach a Berry plant.
It can still notice you, and may give up if its way is blocked, the fruit disappears or it needs shelter.
The **Wild Pokémon foraging** switch works independently of habits and pair interactions.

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

- Each place above has a 20% chance of one trail per two-hour block. The world seed determines where it appears.
  Leaving and coming back within the same block gives you the same result. After you fight the Pokémon, its tracks
  lead nowhere until the block ends. [Snorlax's footprints](#snorlax) on Route 213 are separate.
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

## Ambient wildlife

Try standing beside the pond on Route 205 North. Give the Pokémon two or three tiles of space.
Most start to relax after about four seconds and settle within ten. Walking resets the timer. Running
and cycling can startle them from farther away. Some, like Sneasel, also watch which way you face.

Find **Ambient wildlife** under **Tab → General → More features → Customize...**.
It needs the same settings and BW2 walking sprites as the [birds](#birds), including **Environmental details**
under Graphics. Turn it off to keep just the original bird behaviour. These sightings never block a tile,
start a battle, count as an encounter or write anything to your save.

| Where to look | What to watch for |
| --- | --- |
| Ponds, rivers and the sea | Schools of six Finneon split around you while surfing and regroup after you pass. |
| Open sea, especially Route 223 | A large shadow glides under the waves. Two Remoraid follow Mantine. Occasionally a lone Wailord passes instead. |
| Caves and mines | Zubat hang upside down in groups. Get close and they drop from the ceiling and fly away. |
| Forest edges under the trees | Burmy sway and Spinarak descend on silk. Both pull up into the branches when startled. |
| Sandy beaches | Krabby scuttle sideways, bury themselves and leave bubbles in the sand. |
| Snowfields | Look for a moving trail of powder and a Swinub poking its nose out. A flash of yellow above a snowbank can be a Snorunt. |
| Towns in calm weather | Glameow patrol rooftops. From 19:00 until 06:00, Dustox circle street lamps. |
| Open grassy routes in calm daylight | Three Ponyta gallop past, kicking up dust. Look along the grass on Route 214. |
| Floaroma Town, Floaroma Meadow and Route 204 | In calm daylight, a Beautifly flits between blooms or patches of grass. Wait on foot for it to circle and land on your hat. Take a step to send it fluttering away. |
| Old Chateau and Lost Tower | Turn to shake off a second shadow. Wait for Haunter to grin, rise and slip away. |
| Waterfalls on Route 208, Route 210 after clearing fog, and near Victory Road | Magikarp take turns jumping. They pause as you approach, then try again. Occasionally one clears the falls. Look down from the ledge on Route 208. |
| Jubilife and Hearthome | Mime Jr. copies your steps and turns after a short delay. Stop in an open space and it can walk closer and tilt its head. |
| Snow on Routes 216 and 217 and around Lake Acuity | Walk several tiles through unbroken snow. Sneasel follows your footprints, creeps closer when you stop and hides if you look back. |
| Cycling Road, Routes 201, 202 and 205, and the lakes | Yanma dart above grass. Ride past in calm daylight and one can race your bicycle, overtake you and hover nearby when you stop. |
| Great Marsh and Route 212 South | Look for eyes in the shallows or mud. When the bubbles subside, up to five Wooper surface one by one and tilt their heads together. |
| Eterna Forest, Route 203, rivers and lakes at night | Illumise joins five Volbeat, whose lights start flashing together. Run to scatter them, then stand still and watch a ring form around you. |
| Trophy Garden and Route 212 | Walk a few tiles with a partner. A Ditto can copy it and follow a step behind. Stop and watch your real partner turn to investigate. |
| Canalave, the lakes and Route 205 North at night | Look for a second reflection on the water. Turning makes it disappear. Stand still and your partner may notice Misdreavus before it rises out of the pond. |
| Snowpoint, Acuity Lakefront and Route 217 | Three Spheal roll across open snow. They skid to a stop when you approach, then roll up to your feet one at a time. |
| Routes 212, 225 and 229 | A floating Berry stops when you approach. Wait to see Kecleon appear and eat it. A Psychic-type partner spots it sooner. |
| The lakes and Routes 205 and 209 in daylight | A Buizel skips stones. It pauses when you walk up. If you have a Buizel or Floatzel beside you, the two can take turns. |
| Route 228 in a sandstorm | Cacnea tumble and shuffle in the wind. Stand still to shelter one. A partner at least 1.6 m tall can shelter the whole group. |
| Solaceon Ruins, first and last inscription rooms | Watch the blinking eyes on the wall as you walk up. Stand still for six Unown to circle you. Occasionally more join to spell the first letter of your name (A–Z). |
| Routes 201, 207, 208, 211, 214 and 221 and the lakes in calm daylight | A passing cloud opens to reveal Altaria and four Swablu. Wait and the boldest Swablu may dip down to visit your partner or you before rejoining the flock. |

### Personalities and walking partners

Each member of a group can be shy, watchful, curious, playful or bold. These traits stay with that
individual while the group is around. One Spheal may roll right up to your feet while a shy one
waits in the snow. Once one feels safe, its neighbours gain confidence faster. Several calm group members have
a stronger effect. Moving close again can undo that progress, especially for the shy ones.

Look for this in the Spheal, Cacnea and Swablu groups, as well as in the city birds,
Finneon, Wooper, Magikarp and Volbeat. Each species still has its own habits. None of this changes
a Pokémon’s Nature or friendship.

| Personality | Example |
| --- | --- |
| Timid | Magikarp hesitate for longer. Startled Zubat leave the roost. |
| Cautious | Krabby scuttle into the sand and wait for the beach to quiet down. |
| Curious | Finneon swim closer and Wooper come out to look at you. |
| Playful | Mime Jr. imitates you and Volbeat draw you into their dance. |
| Affectionate | Beautifly can settle right on your hat. |

With **Follower interactions** on, nearby wildlife also responds to the Pokémon actually walking beside you.
Relatives tend to put them at ease. Piplup and its evolutions reassure Wooper, Magikarp and Finneon.
Aggressive partners like Garchomp and natural predators make wildlife keep its distance. Try waiting on
the same bank with two different partners. Hidden or recalled partners have no effect.

Sites depend on the terrain, the world seed and the time of your visit. A Pokémon may be hidden by foreground scenery.
Run `python3 tools/scripts/test_ambient_wildlife.py --build build_linux` for isolated scene checks.
Use `--case snowballs` for individual reactions and confidence spreading, `--case partners` for the Wooper comparison or `--case disabled` for settings and missing sprites.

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
- **By day** these townspeople return to their usual places.
- **On the way** they walk around you and each other. Whoever finds the way blocked for three seconds walks through, so nobody can lock you in.
- **Who doesn't.** 27 people keep to their usual place and only go home at night, out of sight: groups that belong together, such as prams and the boys
  with their DS, and people who talk about what is next to them.

Like the hours, the places follow from the date and time. On the DS, someone saved elsewhere in town stands there until you leave
the town and come back.

`python3 tools/scripts/gen_town_nights.py --spots ETERNA_CITY` draws a town's meeting places. The script picks them: open ground
that people can pass on every side, away from doors, signs, script triggers and the travellers' road. People who shouldn't move are listed at
its top (`SETTLED`). `python3 tools/scripts/test_town_nights.py --at 2026-04-12T18:30` prints who is elsewhere at that time.

## Social interactions

**Tab → General → More features → Customize... → Social interactions** gives the 82 residents who can change meeting places and the 59
named travellers a consistent personality. A traveller keeps it even on a different road. Walkers without
a name keep theirs for the trip. Two people with the same sprite can act differently.

Watch what happens when two people come within two tiles of each other. They turn and take turns speaking,
with small bubbles for a question, a reply, a smile or a musical note. Someone walking past can nod without
breaking stride. You can step up to a neighbour for a greeting, too. Walk away a few tiles before trying again.

| Personality | What to watch for |
| --- | --- |
| Friendly | Seeks company at meeting places and greets you with a smile. |
| Shy | Often keeps to a familiar spot, looks away after a nod and waits longer between conversations. |
| Curious | Looks around, asks questions and turns with a neighbour to look in the same direction. |
| Playful | Hops in greeting and gets both people laughing at a joke. |
| Musical | Hums alone or trades notes with a neighbour as they sway. |
| Brisk | Stretches, prefers short greetings and saves a nod for someone right beside them. |

Press **A** to talk as usual. Travellers sometimes share a detail about themselves. Weather warnings,
news of rare Pokémon and battle invitations still take priority. Conversations and cutscenes interrupt
the gestures. The gestures never move anyone to another tile or change who blocks the way.

This setting works without BW2 assets or **Local scenes**. **Townspeople walk about** lets personality
influence where people spend the morning and evening. **Travellers on the roads** brings the visitors.
Turn **Social interactions** off for the original meeting preferences and dialogue. Nothing new is saved.

`python3 tools/scripts/test_people_social.py --build build_linux` checks a duet, a passing greeting,
traveller dialogue and the off switch in isolated copies of save 1. Add `--case duet`, `passing`, `talk`
or `disabled` to check just one.

## Local scenes

**Tab → General → More features → Customize... → Local scenes** adds 12 recurring scenes to 10 maps. They feature Pokémon and environmental
effects and stay clear of traveller paths. You can walk through them. They never start battles, change wild
encounters or write to your save.

**Vary local scenes daily** picks one of three variations for each place by date. On Route 223, for example,
you might see two Finneon, three Remoraid or four Magikarp. Turn it off to keep the first variation.
Time of day and weather still apply.

| Where | What to watch for |
| --- | --- |
| Sunyshore City | From 07:00 to 17:00 two Electric Pokémon rest by the solar panels. |
| Valley Windworks | From 06:00 to 21:00 one or two Drifloon drift above the grass. Shinx, Pachirisu and Elekid gather during thunderstorms and, with **Moving weather**, in the hour before one. The Friday encounter is unchanged. |
| Eterna Forest | From 05:00 to 20:00 a caterpillar climbs a tree as two Buneary play. At night, eyes blink in the trees. |
| Route 223 | From 07:00 to 20:00 a shoal of fish leaps from the water in sequence. |
| Route 230 | From 07:00 to 20:00 a flock of Skiploom, Hoppip or Wingull rides the wind over the water. |
| Spring Path | Once the path opens, a ghost leads a train of lights through the trees day and night. |
| Seabreak Path | From 07:00 to 20:00 petals blow along the path alongside a flying Pokémon. |
| Flower Paradise | Beautifly circle the flowers at all hours. |
| Fullmoon Island | Lights drift over the island day and night. |
| Newmoon Island | Eyes blink in the shadows at all hours. |

Severe weather interrupts most scenes. The Pokémon need optional Black 2 or White 2 walking sprites.
Without them you can still see lights, eyes, petals and ripples. The scenes work independently of
**Townspeople walk about**, **Living world**, **Travellers on the roads** and **Overworld encounters**.

`python3 tools/scripts/test_local_scenes.py --build build_linux` checks the schedules, daily variations,
missing sprites, terrain and traveller paths. [Scene runs](scene_runs.md#what-a-state-dump-holds) record
each visible participant.

## Rare world events

Open **Tab → Help → Discovery journal** to see where to look, the next possible day and the hours.
**Today only** shows sightings still possible today with the available assets and weather settings.
Combine it with **Undiscovered only** to plan a trip. A sighting's name stays hidden until you discover it.

Walk within three tiles of a visible participant, or five for the feeding frenzy, meteor shower and canal
lanterns. Get close to the lost Pokémon, egg or dig itself to see what happens. A gold sparkle marks your
first discovery. No button press is needed.

On Route 219, approach the bottle at the water's edge, then follow the footprints west. Stand next to
the red X to reveal the chest and record the discovery. Finish the trail in one visit. The treasure is a
journal entry and leaves your Bag unchanged.

The journal saves with the game in `saveN.bin.run.ini` under `[Scenes]`. You can revisit a discovery.
The calendar follows the game clock, so reloading on the same day keeps the same schedule. Overnight
events run through midnight. Heavy rain and thunderstorms interrupt outdoor sightings.

**Rare world events** works independently of **Local scenes**, **Living world** and **Overworld encounters**.
An active event takes precedence over any local scene on the same map. Turning off events keeps your journal. These scenes never block a path, start a battle or count as a catch. Without the
optional BW2 sprites, nine events still appear. Look for the camp, meteors, juggler, fossil dig, lanterns,
fireflies, snowman, treasure hunt and fireworks.

<details>
<summary>All 24 discoveries and their schedules</summary>

| Where | When | What to look for |
| --- | --- | --- |
| Route 211 west | 20:00–03:00 every 30 days, clear skies | Five Clefairy dance in a ring near the bridge. |
| Route 202 | 05:00–10:00 every six days | A Staravia leads six Starly across the north end of the route. |
| Oreburgh Gate 1F | All day every nine days | A sleeping Steelix rests south of the main path. |
| Floaroma Town | 09:00–18:00 every seven days | A lost Skitty finds its trainer when you come close. |
| Route 213 | 06:00–20:00 within an hour after heavy rain or thunder clears | Help a stranded Finneon back into the sea. Requires [Moving weather](#moving-weather). |
| Route 209 | 23:00–02:00 every five days | A ghost procession heads for the Lost Tower. |
| Outside Eterna Forest | 05:00–17:00 every eight days | Follow the prints from an abandoned tent to a pair of eyes. |
| Route 222 | 14:00–19:00 every six days | Wingull dive over a school of leaping fish. |
| Route 207 | 16:00–21:00 every seven days | A Luxray guards three Shinx that retreat when you approach. |
| Verity Lakefront | 03:00–06:00 every eleven days, clear skies | A Cresselia silhouette flies away as you approach. |
| Route 201 | 20:00–04:00 every eight days, clear skies | Meteors streak overhead. With BW2 sprites, Lunatone watches too. |
| Hearthome City | 10:00–16:00 every seven days | Breeders parade with their Pokémon outside the Contest Hall. |
| Sandgem Town | 08:00–15:00 every nine days | A scientist's double by the lab turns out to be Ditto. |
| Jubilife City | 12:00–19:00 every seven days | A street juggler throws a Poké Ball extra high when you join the crowd. |
| Oreburgh City | 07:00–16:00 every eight days | Workers uncover a spiral fossil north of the mine. |
| Canalave City | 19:00–23:00 every ten days | Glowing paper lanterns drift down the canal by the ferry. |
| Eterna Forest | 20:00–02:00 every six days | Lights spiral up near the south entrance. With BW2 sprites, Volbeat and Illumise emerge. |
| Snowpoint City | 09:00–17:00 every seven days | Two children finish building a snowman. |
| Solaceon Town | 06:00–12:00 every nine days | A spotted Egg hatches into Togepi outside the Day Care. |
| Valley Windworks | 15:00–21:00 every eight days | Three Magnemite spiral together to form Magneton. |
| Route 212 south | 17:00–22:00 every six days | Poliwag answer a Politoed in unison when you join the audience. |
| Route 208 | 10:00–16:00 every seven days | Pinsir and Heracross lock horns near the Berry Master's house. |
| Route 219 | 05:00–18:00 every ten days | A message in a bottle leads to a buried chest. |
| Sunyshore City | 20:00–23:00 every twelve days, clear skies | Spectators watch fireworks by the lighthouse. |

</details>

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
Follower interests and gestures are in `src/port/gameplay/follower_world.c`.
The species, pairings and timed gestures for habits and interactions are in `src/port/gameplay/wild_activity.c`.
Species-specific conditions and poses are in `src/port/gameplay/wild_quirks.c`.
Environmental play preferences, timing and poses are in `src/port/gameplay/wild_play.c`.
The gesture table also marks which hops, cries and splashes neighbours notice. Edit how far they travel and
who responds in `src/port/gameplay/wild_reactions.c`.
Patrol sizes, routes and the rules for challenging a rival are in `src/port/gameplay/wild_territory.c`.
Family relationships and how each member picks a safe tile are in `src/port/gameplay/wild_herds.c`.
Nest materials, building stages and feeding order are in `src/port/gameplay/wild_nest.c`.
The artwork and Berry handoff are in `src/port/visuals/field_leaves.c`.
Weather preferences are in `src/port/gameplay/wild_weather.c` and foragers in `src/port/gameplay/wild_foraging.c`.
Both use `src/port/gameplay/wild_terrain.c` to find nearby trees and walkable paths.

## Testing

**Tab → Developer → Game clock** sets the game to an exact date and time. The clock runs on from there, or stands still with **Stop the clock**,
and **Use real clock** goes back; so does quitting. The weather, people, lights and wild Pokémon follow at once. A later day also brings what a new day brings
(daily events, berry growth), and that stays in the save. Going back in time undoes nothing.

`PLATINUM_DEBUG_TRAVELLER_BATTLE=1` makes every traveller who can battle ask for one.

`python3 tools/scripts/test_follower_world.py --build build_linux` checks play, tracks, traveller greetings and
naps with save 1 and BW2 sprites. Use `--case play`, `tracks`, `partner` or `nap` to run a single case.

`python3 tools/scripts/test_wild_behavior.py --build build_linux --live` checks Shinx playing tag with chain reactions on and off,
Starly seeking shelter and Pachirisu shaking a tree on Route 203. It follows a falling Berry and the rustle it provokes
on Route 221, and verifies the yield stays the same. It also checks Luxray patrols, a standoff, a Bidoof
backing away and a Luxio breaking off a chase at the edge of its territory. The family checks cover
a Bibarel calling a Bidoof back and confronting a Luxio, a Staravia shielding a Starly from a runner
and ordinary herds with families switched off. The nesting checks follow Staravia through three
deliveries and a return trip, watch Luxio guard a grass nest and check families with nesting off.
On Route 221 the feeding checks follow a Berry from its plant to a Starly, verify that the yield
is unchanged and check that parents still nest and Pokémon still forage with feeding off.
On Route 212 the play checks follow Buizel into a puddle and interrupt a second visit by walking up to it.
On Route 203 they check Ponyta rolling, Wurmple climbing and Ponyta grazing with play switched off.
These checks use BW2 sprites and a copy of save 1 with ripe plants on Route 221.

`python3 tools/scripts/test_wild_behavior.py --build build_linux --live-quirks` follows a Chatot copying
Psyduck, a Kricketot duet, Gastly’s fade, a thunderstorm, snow on Route 217, tree runs and rock drills,
a race by Fuego Ironworks, a Clefairy gathering, Abra’s teleport and how Sudowoodo and Geodude
keep still. It also checks the switch with quirks off.

`PLATINUM_DEBUG_VISIBLE_WILD=<species>:<level>` overrides regular spawns with that Pokémon.
A comma-separated list cycles through the species by spawn slot. State dumps list them in `field.wild`
([scene runs](scene_runs.md#what-a-state-dump-holds)). With a save that has a party around level 26:

```sh
# Watch Shinx play tag on Route 203. The trace records the pair and neighbours joining in.
python3 tools/scripts/scene.py --map 344:232:748 --clock 2026-04-12T14:00 --set prj.Cheats.DisableRandomEncounters=false \
  --set prj.General.60Fps=false --set prj.Developer.OverworldEncounterCount=12 --env PLATINUM_DEBUG_WEATHER=0 \
  --env PLATINUM_DEBUG_VISIBLE_WILD=403:5 --trace --shot field+92 --shot field+124 --dump field+600
# Watch Buizel jump and land in a puddle on Route 212 South.
python3 tools/scripts/scene.py --map 371:453:851 --clock 2026-04-12T14:00 --set prj.Cheats.DisableRandomEncounters=false \
  --set prj.General.60Fps=false --set prj.Developer.OverworldEncounterCount=8 --env PLATINUM_DEBUG_WEATHER=0 \
  --env PLATINUM_DEBUG_VISIBLE_WILD=418:5 --trace --shot field+105 --shot field+119 --dump field+230
# Starly shelter in heavy rain on Route 203. Use 3,3,3,0,0 to watch the rain stop.
python3 tools/scripts/scene.py --map 344:232:748 --clock 2026-04-12T14:00 --set prj.Cheats.DisableRandomEncounters=false \
  --env PLATINUM_DEBUG_VISIBLE_WILD=396:5 --env PLATINUM_DEBUG_WEATHER=3 --trace --shot field+300
# Watch Pachirisu visit ripe Berry plants on Route 221.
python3 tools/scripts/scene.py --map 392:280:921 --clock 2026-04-12T14:00 --set prj.Cheats.DisableRandomEncounters=false \
  --set prj.General.60Fps=false --set prj.Developer.OverworldEncounterCount=12 --env PLATINUM_DEBUG_WEATHER=0 \
  --env PLATINUM_DEBUG_VISIBLE_WILD=417:5 --trace --shot field+137 --dump field+300
# A Luxray standoff followed by a Bidoof backing away on Route 221.
python3 tools/scripts/scene.py --map 392:280:921 --clock 2026-04-12T14:00 --set prj.Cheats.DisableRandomEncounters=false \
  --set prj.General.60Fps=false --set prj.Developer.OverworldEncounterCount=12 --env PLATINUM_DEBUG_WEATHER=0 \
  --env PLATINUM_DEBUG_VISIBLE_WILD=405:5,399:5 --trace --shot field+166 --shot field+186 --shot field+362 --shot field+389
# Step out of a Luxio's territory on Route 203. Move at field+84 to leave during the warning.
python3 tools/scripts/scene.py --map 344:232:748 --clock 2026-04-12T14:00 --set prj.Cheats.DisableRandomEncounters=false \
  --set prj.General.60Fps=false --set prj.Developer.OverworldEncounterCount=6 --env PLATINUM_DEBUG_WEATHER=0 \
  --env PLATINUM_DEBUG_VISIBLE_WILD=404:50 --trace --shot field+81 --key field+110:up:8 --dump field+220
# A family on Route 208 with the regular encounter table. The herd depends on the world seed.
python3 tools/scripts/scene.py --map 354:437:725 --clock 2026-04-12T06:00 --set prj.Cheats.DisableRandomEncounters=false \
  --set prj.General.60Fps=false --set prj.Developer.OverworldEncounterCount=12 --env PLATINUM_DEBUG_WEATHER=0 \
  --trace --shot field+60 --shot field+107
# Run past a Staravia and two Starly on Route 203.
python3 tools/scripts/scene.py --map 344:232:748 --clock 2026-04-12T14:00 --set prj.Cheats.DisableRandomEncounters=false \
  --set prj.General.60Fps=false --set prj.Developer.OverworldEncounterCount=6 --env PLATINUM_DEBUG_WEATHER=0 \
  --env PLATINUM_DEBUG_VISIBLE_WILD=397:16,396:5,396:5 --trace --key field+78:b+right:8 --shot field+115 --dump field+185
# Stay still to watch Staravia build a nest on Route 203, then follow its return in the trace.
python3 tools/scripts/scene.py --map 344:232:748 --clock 2026-04-12T14:00 --set prj.Cheats.DisableRandomEncounters=false \
  --set prj.General.60Fps=false --set prj.Developer.OverworldEncounterCount=6 --env PLATINUM_DEBUG_WEATHER=0 \
  --env PLATINUM_DEBUG_VISIBLE_WILD=397:16,396:5,396:5 --trace --shot field+227 --shot field+291 --shot field+590 --dump field+770
# Watch Staravia bring a Berry from the Route 221 plants to a Starly at the nest.
python3 tools/scripts/scene.py --map 392:275:921 --clock 2026-04-12T08:00 --set prj.Cheats.DisableRandomEncounters=false \
  --set prj.General.60Fps=false --set prj.Developer.OverworldEncounterCount=6 --env PLATINUM_DEBUG_WEATHER=0 \
  --env PLATINUM_DEBUG_VISIBLE_WILD=397:16,396:5,396:5 --trace --shot field+424 --shot field+454 --shot field+548 --dump field+600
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
# Two people trade a joke in Jubilife
python3 tools/scripts/scene.py --map 3:185:757 --clock 2026-04-12T18:30 --set prj.General.60Fps=false --env PLATINUM_DEBUG_WEATHER=0 --shot field+42 --shot field+76
# Local scene before a thunderstorm at the Windworks
python3 tools/scripts/scene.py --map 200:242:660 --wide --clock 2026-07-19T15:15 --set prj.General.MovingWeather=true --shot field+82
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
