# Gameplay configuration

Gameplay rules belong to each save. They are chosen at New Game, edited in **Tab → Gameplay**, and kept in a run file next to the save (`save1.bin.run.ini` for `save1.bin`, see [nuzlocke.md](nuzlocke.md#run-files)). The `.sav` itself never holds them, so it stays DS-compatible. There is no game-wide gameplay config: a `gameplay_config.ini` left over from an older version is read only for saves that have no run file yet (see below) and is never changed.

There are two sets of rules to start from:

- **Single-screen mod** (the default): the mod's quality-of-life rules. The tables below list them.
- **Classic Platinum**: the original rules. Every boolean option is off, there is no level cap, BP prices are unchanged, Rare Candy costs 48 BP, trade evolution is trade-only, and all multipliers and shiny rolls are 1.

## New games

The [new-game setup screen](nuzlocke.md#the-setup-screen) picks one of the two, plus the Randomizer toggle, the level cap and Nuzlocke mode. For other changes, start the game and edit them in the Tab menu.

## Saves without a run file

A save without a run file, such as one from an older version, an imported save or a copy made without its run file, plays with the **Single-screen mod** rules and Nuzlocke off. If a `gameplay_config.ini` from an older version is in the game folder, its `[Gameplay]` values replace those rules, so a run started under the old global config keeps its settings (options missing from the ini keep the Single-screen mod value). The next in-game save writes its run file, and from then on the save ignores the ini. Copy `save1.bin.run.ini` along with `save1.bin` to keep a save's rules and Nuzlocke progress.

If a run file exists but can't be read (a line that isn't `[section]` or `key=value`, for example), the save plays with the same default rules, the Tab page is locked and says so, and the game leaves the file as it is. Nuzlocke mode and randomizers are off until the file is fixed.

## Edit through the TAB menu

With a save loaded or a new game started, open **Tab → Gameplay** to see the current rules. The page groups them into evolution and eggs, encounters and events, progression and prices, moves and tutors, and battle rules. Options whose label doesn't say everything have a short explanation below it. Choice options use a drop-down; numeric options use sliders; hover one for its range, drag to adjust, or Ctrl+click to type an exact value. At the title screen and on the setup screen no save is loaded, so the options are greyed out.

Changes apply at once, without a restart. They are written to the run file when the game saves, together with the save, so quitting without saving undoes them. This does not undo gameplay changes already saved, such as evolutions or removed egg cycles.

The randomizers (`randomizedStarters`, `shuffledGymLeaders`, `randomizedTrainers` and `randomizedWildEncounters`) are switched on or off together at New Game. In Tab → Gameplay, the page shows them but can't change them. The same goes for `missingWildSpecies` and `expCap` in a run started from a [world code](randomizer_seeds.md). Nuzlocke mode and the dupes clause aren't on the page.

## Editing a run file

With the game closed, you can edit the `[Gameplay]` section of a run file in a text editor. This is the only way to change a randomizer on an existing save. The next time the save is loaded, the game reads the file; while a save is loaded, saving rewrites it and replaces outside edits.

To add a run file to a save that has none, load the save and save in game once. A file you write yourself only needs the options you want to change:

```ini
[Gameplay]
freeMoveRelearning=false
freeMoveTutors=false
```

Every omitted option keeps its Single-screen value.

## Fixed defaults for ROM hacks

Set your hack's defaults in `GameplayConfig_LoadDefaults`, after its call to the Single-screen mod preset, in [`src/port/gameplay/gameplay_config.c`](../src/port/gameplay/gameplay_config.c), and rebuild. These are the rules of the setup screen's **Single-screen mod** choice, of saves without a run file, and of options missing from a run file; the setup screen also uses the default level cap. Randomizer starts on only if all four randomizer defaults are enabled. **Classic Platinum** ignores them.

## Run file format

- Use one `name=value` entry per line under `[Gameplay]`. Section and option names are case-sensitive.
- Booleans accept `true`, `false`, `TRUE`, `FALSE`, `1`, or `0`. Mixed-case values such as `True` are ignored.
- Numbers must be non-negative decimal integers within the option's range. Negative numbers, fractions, and values outside the range are ignored.
- Use lines beginning with `;` for comments. The game rewrites the file when it saves, which drops your comments.
- Missing and invalid options keep their default. If an option is repeated, the last valid value wins.
- Loading a save prints a `[config]` line for each `[Gameplay]` entry it ignores.
- A line that isn't `[section]` or `key=value` makes the **whole file** unreadable (see above).

## Boolean options

Set an option to `true` to enable the described behavior. **Default** is the Single-screen mod value; Classic Platinum sets every option to `false`.

| Option | Default | Behavior when enabled |
| --- | --- | --- |
| `prohibitBattleItems` | `false` | Blocks player Bag items in battle except Poké Balls. Held-item effects and opponents' items still work. |
| `forceSetBattleStyle` | `false` | Always uses Set style, suppressing the Shift prompt regardless of the saved Options selection. |
| `unlimitedVitaminEVs` | `true` | Vitamins can raise a stat past 100 EVs, up to the normal 255 per-stat and 510 total EV limits. EV-reducing berries retain normal behavior. |
| `forgettableHMs` | `true` | HM moves can be replaced when learning another move, including after leveling up in battle. |
| `unlearnedHMs` | `true` | Compatible non-egg party members can use HMs without learning them, once the HM itself is in the bag. Interact with obstacles or use **HMs** in the Pokémon's party menu. Badge and location restrictions still apply; non-HM field moves still need to be learned. |
| `nuzlockeHMFallback` | `true` | In a Nuzlocke run, any hatched party member can use an HM in the bag that no party member knows or could learn, so a run with few catches can't get stuck. Badge and location restrictions still apply. New Game also turns it on for a randomized Nuzlocke with the Classic Platinum rules. |
| `freeMoveRelearning` | `true` | The Pastoria City Move Maniac requires and consumes no Heart Scale. Other move tutors are unaffected. |
| `freeMoveTutors` | `true` | All three shard move tutors require and consume no shards. Their displayed costs and greetings follow this setting. |
| `mainStoryMoveTutors` | `true` | The Route 212 tutor offers all three shard tutors' move lists, including Survival Area moves. Compatibility and known-move checks still apply. Use `freeMoveTutors` separately to remove shard costs. |
| `unlimitedGreatMarshSteps` | `true` | Stops counting Great Marsh steps and disables the 500-step exit. The entry fee and Safari Ball limit remain. Disabling this resumes counting from the saved counter. |
| `zeroEggCycles` | `false` | New eggs have zero remaining hatch cycles; existing party eggs are set to zero at their next hatch check. Hatching still needs a hatch check. Disabling this does not restore cycles already removed. |
| `instantHoneyTrees` | `true` | Unexpired, slathered trees become encounter-ready when checked again, skipping the six-hour wait. Already-slathered trees work too. Encounter tables, failure chances, Honey costs, and the 24-hour expiration remain. |
| `guaranteedFishing` | `true` | Guarantees a bite at valid fishing spots and automatically reels in the Pokémon. Encounter selection and battle capture rates remain unchanged. |
| `infiniteTMs` | `true` | Teaching a move does not consume its TM. Selling or discarding it still removes it. HMs remain reusable either way. |
| `levelUpHeldItemEvolutions` | `true` | Held-item evolutions, including held-item trade evolutions, trigger on the next level-up with the required item at any time of day. The item is consumed. Normal trade evolution remains available. |
| `natureAndIVNPCs` | `true` | Adds a free nature changer and IV trainer by the Fight Area docks when you enter the map. Choose a Hidden Power type for 70 power and as many 31 IVs as possible (the rest are 30). Dark gives six 31s. Nature changes preserve gender, ability, shininess and Wurmple’s evolution branch but can change Spinda’s spots. Turning this off leaves trained Pokémon unchanged. |
| `instantSpiritomb` | `true` | Skips Underground conversations when encountering Spiritomb. An Odd Keystone is still required; already-inserted Keystones work, and each successful encounter still uses one. |
| `regisWithoutEventRegigigas` | `true` | The Rock Peak, Iceberg and Iron Ruins statues no longer require an event (fateful encounter) Regigigas in the party, which breaks the loop with Snowpoint Temple's Regigigas needing all three Regis. The game must still be completed and each ruins' floor dots stepped on. |
| `gbaSlotAllGames` | `true` | A [loaded Slot-2 cartridge](../README.md#pal-park-migration) takes priority for encounters. Otherwise acts as if a GBA game (Ruby, Sapphire, Emerald, FireRed or LeafGreen) were in the DS's GBA slot, a different one each day by the system date. Once you have the National Dex, that game's species fill grass slots 8 and 9 (4% each) at the retail rate, covering normal grass, the Great Marsh and its binoculars, and visible encounters. The route encounters Pokétch app shows them on a separate page titled with today's game. The Pal Park lobby gift lady hands out every game's gift regardless of the day (Crown, Tiara, then the Seafloor, Underground and Sky backdrops), one per visit, until you own them all. |
| `raisedRareEncounterRates` | `true` | No encounter slot is below 4%. Grass slots become 13/13/10/10/10/10/5/5/6/6/6/6% (retail 20/20/10/10/10/10/5/5/4/4/1/1). Surf and the Old Rod become 57/30/5/4/4% (retail 60/30/5/4/1), the Good and Super Rods 37/40/15/4/4% (retail 40/40/15/4/1). Magnet Pull, Static and the Poké Radar are unaffected. |
| `missingWildSpecies` | `true` | Adds the Pokémon Platinum has no wild encounter for, in slots whose species stays in the same table or is common elsewhere: Murkrow and Misdreavus in Eterna Forest at night (for Kricketot and Hoothoot), Trapinch on Route 206 by day (for Ponyta) and Stunky there at night (for Zubat), Stunky on Route 214 at night (for Zubat), Glameow on Route 218 by day (for Chatot), Skuntank on Route 221 by day (for Roselia), Purugly on Route 222 by day (for Chatot), Clamperl surfing on Route 223 (for one of the Mantyke slots), and Flygon and Vibrava on Route 228 (for one Dugtrio slot and one Diglett slot). The Pokétch route encounters app shows them; the Pokédex area map does not. Applies from the next area you enter. Disabling it restores the retail tables. |
| `feebasWaterStoneEvolution` | `true` | Feebas evolves with a Water Stone instead of leveling up with sufficient Beauty. Disabling it restores Beauty evolution and removes the Water Stone alternative. |
| `levelCapExpBoost` | `true` | Only with a level cap (see below). Pokémon below the cap gain extra exp: +1/16 one level under it, +1/8 two levels under, +1/4, +1/2, and double exp five or more levels under. |
| `rareCandyRespectsCap` | `true` | Only with a level cap. Rare Candy has no effect on a Pokémon at or above the cap ("It won't have any effect"); the candy isn't used up. |
| `bpShopStarters` | `true` | The southwest attendant at the Battle Frontier's Exchange Service Corner asks whether you want items or Pokémon. Pokémon offers Bulbasaur, Charmander, Squirtle, Chikorita, Cyndaquil, Totodile, Treecko, Torchic, Mudkip, Turtwig, Chimchar and Piplup at Lv. 5 for 32 BP each, any number of times. The Pokémon goes to the party, so one slot must be free. |
| `mythicalEvents` | `true` | The Darkrai, Shaymin and Arceus events need only their key item, not a distribution. After waking the boy in Canalave City, his mother gives the Member Card for the Harbor Inn. Rowan hands over Oak's Letter in Sandgem Town once the League is beaten and you have the National Dex; Oak then waits on Route 224. The Azure Flute for the Spear Pillar comes from beating Iris on Iron Island. Without the BW2 ROM, the Picnicker in Iris's place gives it once you have caught Dialga, Palkia and Giratina. |
| `frontierBrainMythicals` | `true` | Each Battle Frontier gold print also brings a Lv. 50 mythical: Mew (Tower), Celebi (Hall), Jirachi (Arcade), Deoxys (Factory) and Manaphy (Castle), once each. It goes to the PC if the party is full. For gold prints you already have, or if there was no room, the southwest attendant at the Exchange Service Corner hands them over. |
| `extraRoamers` | `true` | Professor Oak in Eterna City sends out more roaming Pokémon after the three birds: first Raikou, Entei and Suicune, then Latias and Latios, all Lv. 60. Talk to Oak once every Pokémon of the last wave has been caught or knocked out. Knocked-out ones return after you beat the League again and talk to Oak. The Pokétch's Marking Map tracks them. They are kept in the [run file](nuzlocke.md#run-files), so a save without one loses them. While the option is off they wait where they are. |
| `hiddenLegendaries` | `true` | Six Lv. 70 legendaries wait in the overworld once the League is beaten and you have the National Dex, see [Hidden legendaries](#hidden-legendaries). |
| `disableOverworldPoisonDamage` | `true` | Skips walking poison damage and its visual/survival effects. Poison status and battle damage remain. |
| `betterMunchlaxOdds` | `true` | Munchlax's honey tree group comes up 15% of the time on the four trees your trainer ID picks (originally 1%) and 5% on every other tree (originally never). The share comes from each kind of tree's most common group; the chance of nothing showing up is unchanged. |
| `weekdayEventsAnyDay` | `true` | Events tied to a weekday run every day: Drifloon at the Valley Windworks, the rival's battles in the Survival Area, and the Sunyshore Market sells the seals of all seven days. Julia in Sunyshore gives the day's ribbon, or the next one your Pokémon lacks if it has that one. Each event still happens once a day at most. |
| `multipleRegisteredItems` | `true` | **Register** in the bag adds an item instead of replacing the last one. With more than one registered, Y opens a menu to pick from, in the order you registered them. The first one is stored in the save as before, the others in the run file. Turned off, Y uses the first one only. |
| `partyMenuPC` | `false` | Adds **PC** to a Pokémon's party menu, which opens the boxes in Move Pokémon mode. Not in gyms, the Pokémon League's battle rooms, Nuzlocke runs, the Great Marsh, Pal Park, the Underground, Battle Frontier facilities or link rooms, nor while surfing. |
| `typeEffectivenessHints` | `false` | The move menu shows how well the selected move's type matches up (×0 to ×4), and the target prompt does in double battles. Only for species you had seen before the battle. It doesn't give away abilities or held items, so Earthquake against Bronzong shows ×2 even if it has Levitate. Moves with fixed damage only show ×0. Not in link battles. |
| `partyExpShare` | `false` | Party Pokémon that didn't battle get half of what a participant gets, without taking anything from it. Fainted Pokémon and Eggs get nothing, and holders of an Exp. Share get only that item's share. `expMultiplier` and the level cap apply as usual. They also gain effort values, like Exp. Share holders. |
| `randomizedStarters` | `false` | Rowan's briefcase holds a grass, fire and water starter from Gen 1-4, each type picked separately (Bulbasaur/Chikorita/Treecko/Turtwig, Charmander/Cyndaquil/Torchic/Chimchar, Squirtle/Totodile/Mudkip/Piplup). The pick comes from the save's [seed](randomizer_seeds.md), so a save always gets the same three. Barry's and Lucas's/Dawn's starter lines in every battle (and Dawn's/Lucas's Pokémon in the catching tutorial) become the matching lines with their level-up moves. Story events keyed to the starter (masks, dolls, rival teams) use the type slot. Turning it on for a game in progress (in the run file) changes the rival's teams but not your Pokémon; Gardenia's, Flint's and other trainers' Sinnoh starters stay. Amity Square still only admits the Sinnoh lines. |
| `shuffledGymLeaders` | `false` | Each gym hosts a different leader: a shuffle of the eight, fixed per save by its [seed](randomizer_seeds.md) (a leader can stay home). The leader's overworld sprite, battle name, sprite and battle lines follow; the gym building, puzzle, badge, TM and pre- and post-battle dialogue stay the gym's. Every leader has eight teams, one per badge count (3-5 Pokémon, aces at Lv. 14/22/26/32/37/41/44/50, matching the level cap), built from their Platinum and Battleground Pokémon with level-up moves and no held items. Bag items and IVs follow the badge count, like the original leader of that gym. The gym trainers get the Pokémon of the matching trainers in the hosted leader's home gym, evolved or devolved to fit their levels (stone, trade and move evolutions from Lv. 40). Rematches at the Battleground and Volkner in the Fight Area are unchanged. Changed for a game in progress, it takes effect when you next enter the gym. |
| `randomizedTrainers` | `false` | Trainers' Pokémon become the species the wild option maps them to (the same per-save permutation, so a trainer's Starly is your wild Starly's replacement), evolved or devolved to fit each Pokémon's level. Works without `randomizedWildEncounters`. Gym leaders (including shuffled ones), the Elite Four, Cynthia, Iris, the Tower Tycoon and the Battle Frontier are unchanged. Gym trainers keep the gym shuffle's species while `shuffledGymLeaders` is on. Replaced Pokémon get default level-up moves and abilities and keep their held items. The save's three starter lines are outside the mapping, so the rival's starter follows `randomizedStarters` only. |
| `randomizedWildEncounters` | `false` | Every Gen 1-4 species stands for another one with a base stat total within about 15% (widened when none is left), fixed per save by its [seed](randomizer_seeds.md). It applies to grass (all times of day), swarms, the Poké Radar, the GBA slots, surfing, all rods, Feebas tiles, honey trees, the Great Marsh, the Trophy Garden, Drifloon, Rotom and Spiritomb, the Eevee, Porygon and fossil gifts, and the Togepi and Riolu eggs (which hatch the base form). Each replacement is evolved or devolved to fit the slot's level (friendship evolutions from Lv. 35, stones, trades and items from Lv. 40). Legendaries, mythicals, Unown and your three starter lines keep their own species. One of the common grass slots on Routes 201-204, Oreburgh Gate and Lake Verity always offers a Pokémon whose line learns Cut, Surf, Strength, Rock Smash, Waterfall and Rock Climb between them. The Pokédex shows the National Dex from the start and its area maps follow the mapping (a replacement evolved or devolved to fit a level is listed under the species it was rolled as). Rowan's National Dex check counts as passed after the Hall of Fame. Scripted text and overworld sprites (Drifloon, the gift NPCs' lines) still name the original Pokémon. Changed for a game in progress, it takes effect when you next enter a zone. |

## Level cap

`expCap` takes `none` (default and Classic Platinum), `hard` or `soft`, the same variants as pokeemerald-expansion's `B_EXP_CAP_TYPE`. Only these names are accepted; anything else is ignored.

The cap is the strongest Pokémon of the next gym leader, by badge count. After eight badges it is Cynthia's, which also covers the Elite Four. It lifts once you enter the Hall of Fame:

| Badges | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | Hall of Fame |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Cap | 14 | 22 | 26 | 32 | 37 | 41 | 44 | 50 | 62 | 100 |

- **hard**: a Pokémon at or above the cap gains no exp, and no "gained Exp. Points" message appears. As in Expansion, one exp gain can still carry a Pokémon below the cap past it.
- **soft**: a Pokémon at or above the cap gains 1/4 of the exp at the cap, 1/8 one level over it, then 1/16, 1/32, and 1/64 from four levels over.

The cap applies to the final battle exp, after the Lucky Egg, trainer-battle and traded-Pokémon bonuses and `expMultiplier`, including Exp. Share. Effort values are still gained. Day Care exp is not capped. `levelCapExpBoost` and `rareCandyRespectsCap` above only take effect while a cap is set.

## Nickname offers

**Tab → Speed & text → Ask for a nickname** controls automatic naming offers for caught Pokémon, hatched eggs (including Manaphy), your starter, gift Eevee/Porygon, and revived fossils:

- **Always** opens the keyboard directly, skipping the nickname question, backdrop, and caught-Pokémon slide. You can still leave without choosing a nickname.
- **Never** skips the entire nickname presentation, keeping the species name. New Pokédex entries still appear. Closing an entry finishes the catch directly, without creating the nickname screen; full-party catches go straight to the PC without an additional transfer screen. Previously registered species retain the normal PC transfer message.
- **Ask** (default) preserves the original Yes/No prompt.

Changes save automatically to `[General]` in `sim_config_prj.ini` as `NicknameMode=Ask`, `Always`, or `Never`, and apply to the next naming offer without restarting. Missing values default to Ask; invalid values are ignored. The Name Rater, fixed nicknames, and events without a naming offer retain their original behavior.

## Fast BW battle introductions

**Tab → Speed & text → Fast wild battle intro** is enabled by default for shorter wild encounters. This setting saves automatically to `sim_config_prj.ini` and applies to the next battle when BW2 visuals and extracted assets are available. It has no effect on Platinum visuals. An explicitly saved `FastWildBattleIntro=false` remains disabled. Trainer battles use their full introductions. The former `fastTrainerBattleIntro` gameplay option has been removed; existing entries are ignored.

**Tab → Speed & text → Disable low-HP beep** silences the low-HP warning in Platinum and BW2 battles. It applies immediately and saves to `sim_config_prj.ini`. The former `disableLowHPBeep` gameplay option has been removed; existing entries are ignored.

**Tab → Speed & text → Improved Pokétch** is enabled by default. It adds a Pokétch app after the retail apps that lists the wild Pokémon of the area you are in: grass or cave (with the current time of day's slots), Surf, each rod, and today's [visitors](living_world.md#visitors). Tap the screen, or press A/Left/Right in the Pokétch menu, to switch method. Species you have not seen in the Pokédex show as a question mark; species you own get a Poké Ball mark. The app is never written to the save, so turning the option off removes it and saves stay DS-compatible. It saves to `sim_config_prj.ini` as `ImprovedPoketch`. The former `poketchRouteEncounters` gameplay option has been removed; existing entries are ignored. The weather forecast app after it belongs to [Moving weather](living_world.md#moving-weather).

**Tab → Speed & text → Single-screen bag** is enabled by default. With the single-screen (`top_only`) layout the bag shows each pocket as a grid of item icons, with the selected item's name and count below it; X or Y switches to a list of icons with names. Left and Right past the edge of the items change pockets, as L and R do. Turning it off keeps the classic bag. It applies the next time the bag opens and saves to `sim_config_prj.ini` as `GridBag`.

Fast openings skip the encounter text and opening camera shots, show the player throwing their Poké Ball and releasing their Pokémon at twice the usual effect speed, and then proceed to battle. Opponent and health-box setup still runs. The option applies only when BW battle view is active. Link and recorded battles, the first battle, catching tutorial, Safari Zone, Pal Park, and Giratina's special entrance retain their existing presentation. Later switches and battle animations are unaffected. The exact speedup varies with text, encounter animations, and system performance.

With BW2 battle visuals, a successful capture of a new species fades from the capture camera directly into its Pokédex entry. The camera return and the brief “data was added” message are hidden during this transition. Previously registered species and special capture modes keep their existing flow.

The nickname prompt uses the Black 2 / White 2 Pokédex backdrop when **BW2 battle visuals** is enabled and the backdrop is available. Use **Re-extract BW2 ROM** to add it to an older extraction.

## Developer encounter settings

**Tab → Developer → Overworld encounters → Overworld encounter count** controls the maximum number of visible wild Pokémon. It defaults to `8`, accepts `0–30`, and saves automatically as `OverworldEncounterCount` under `[Developer]` in `sim_config_prj.ini`. Changes affect new spawns immediately; existing Pokémon remain until they leave. `0` stops new spawns. Available space and map objects can limit the actual count. Overworld encounters must be enabled.

How the visible Pokémon sleep, flee and chase is described in [living_world.md](living_world.md).

## Numeric options

Classic Platinum uses `100`, `48`, `0`, and `1` for every other numeric option. `expCap` is described under [Level cap](#level-cap), and the berry and Feebas options under [Berries and Feebas](#berries-and-feebas).

`expMultiplier` (Tab → Gameplay → **Exp multiplier**) takes `0.1`, `0.25`, `0.5`, `0.75`, `1`, `1.5`, `2`, `3`, `5` or `10`; the default is `1` in both rule sets, and any other value is ignored. It scales battle exp after the Lucky Egg, trainer-battle and traded-Pokémon bonuses, including Exp. Share, rounding down but never below 1. The level cap applies after it, so a hard cap still gives no exp. Day Care exp and effort values are unchanged.

## Hidden legendaries

With `hiddenLegendaries`, each of these can be caught once. One that you knock out or run from returns after you beat
the League again; if you lose, it stays. "Caught" means caught in the Pokédex, except for Heatran.

| Pokémon | Place | Also needs |
| --- | --- | --- |
| Lugia | Route 220, on the water | Articuno, Zapdos and Moltres caught |
| Ho-Oh | Lost Tower, top floor | Raikou, Entei and Suicune caught (nothing with `extraRoamers` off) |
| Groudon | Stark Mountain, Heatran's room | Heatran caught there |
| Kyogre | Mt. Coronet B1F, in the lake | Nothing; Defog makes it easier to see |
| Rayquaza | Spear Pillar | Groudon and Kyogre caught |
| Mewtwo | Back of Victory Road 1F | Nothing |

Their overworld sprites come from the BW2 ROM. Without it, a Poké Ball stands there instead.

## Berries and Feebas

These four take only the listed names; any other value is ignored. Classic Platinum uses the first value of each.

| Option | Default | Values | Effect |
| --- | --- | --- | --- |
| `berryGrowthSpeed` | `4` | `1`, `2`, `4`, `8`, `24` | Divides the length of each growth stage (planted, sprouted, growing, blooming), at least 1 minute. Ripe berries stay on the plant as long as before, and soil dries at the original rate per hour, so faster growth also means less drying per harvest. A plant mid-stage picks up a faster speed at once. At `24`, a Cheri Berry stage takes about 7 minutes. |
| `berryYieldMultiplier` | `3` | `1`, `2`, `3`, `5`, `10` | Multiplies the berries a plant drops, up to 999. It applies when the berries are counted, so plants that are already ripe follow it too, and the save keeps the original yield. |
| `feebasSpots` | `64` | `4`, `16`, `64`, `all` | How many of the 528 fishing tiles in the Mt. Coronet B1F lake are Feebas spots. The original four are always among them; the extra spots follow the same daily value, so they all move once a day. Each cast at a spot still has a 50% chance to give Feebas. With `randomizedWildEncounters`, the spots stay but give Feebas's replacement (a species of similar strength, fit to Lv. 10-20), and Feebas itself shows up where the species mapped to it would appear. |
| `battleBerries` | `refill` | `default`, `refill`, `infinite` | Your Pokémon's held berries. `default`: berries used in battle are gone. `refill`: a Pokémon that went into battle holding a berry and came out holding nothing gets it back afterwards, whether it ate the berry, flung it, used it for Natural Gift or lost it to a foe's Pluck or Bug Bite. A berry swapped away by Trick stays swapped. `infinite`: also, a Pokémon eating its own berry keeps it, so the berry can trigger again: Sitrus heals each time HP drops to half, pinch berries raise a stat each turn, type-resist berries weaken every hit. Unburden and Recycle then have nothing to work with. Opponents' berries and link and Battle Frontier battles are unchanged. |

## Other numeric options

| Option | Default | Accepted range | Effect |
| --- | --- | --- | --- |
| `bpPricePercent` | `25` | `0–200` | Percentage of original BP prices, rounded up. `50` halves prices; `0` makes them free. Rare Candy uses its separate price below. |
| `rareCandyBPPrice` | `1` | `0–100` | Exact Rare Candy BP price. Overrides `bpPricePercent`; `0` makes Rare Candy free. |
| `tradeEvolutionLevel` | `36` | `0–100` | `0` retains trade-only evolution. `1–100` also allows plain trade evolutions on level-up at or above that level. Held-item trades use `levelUpHeldItemEvolutions` instead. |
| `shinyRolls` | `16` | `0–100` | Total shiny rolls for newly generated eligible Pokémon. `0` and `1` keep original odds; extra rolls each have a 1/8192 chance. Existing Pokémon, fixed-personality gifts, and shiny locks are preserved, as are nature, gender, ability, and Wurmple's evolution branch. |
| `friendshipGainMultiplier` | `2` | `0–10` | Multiplies positive friendship gains after existing bonuses. `0` and `1` retain original gains. Friendship caps at 255; losses, initial friendship, and egg cycles are unaffected. |
| `eggHatchSpeedMultiplier` | `5` | `0–10` | Divides steps per hatch check, rounding down to at least one step. `5` reduces 255 steps to 51. `0` and `1` keep normal timing. Flame Body/Magma Armor bonuses still apply. With `zeroEggCycles`, eggs hatch at their next check. |
| `catchRateMultiplier` | `1` | `0–10` | Multiplies the final catch rate after ball, HP, status, and Safari modifiers. A resulting rate of 255 or higher guarantees capture. `0` and `1` keep original rates. Master Balls and guaranteed catches still work; trainer Pokémon cannot be caught. |

For example, `bpPricePercent=50` makes an ordinary 48 BP item cost 24 BP, but a 1 BP item still costs 1 BP because prices round up. Rare Candy ignores the percentage and always costs `rareCandyBPPrice`. The Pokémon sold with `bpShopStarters` follow the percentage: at the mod's 25%, a starter costs 8 BP.

## Troubleshooting and source reference

If a hand edit doesn't apply, check that the game was closed while you edited, that the file is named after the save (`save1.bin.run.ini`, not `.ini.txt`) and sits next to it, and look for `[config]` and `[run]` lines on the console or in `log.txt`.

The authoritative defaults, option names, ranges, parser and BP pricing are in [`src/port/gameplay/gameplay_config.c`](../src/port/gameplay/gameplay_config.c); run files are read and written by [`run_config.c`](../src/port/gameplay/run_config.c). The regression checks can be run against a configured Linux build with:

```sh
python3 tools/scripts/test_gameplay_config.py --build build_linux
python3 tools/scripts/test_nuzlocke.py --build build_linux
python3 tools/scripts/test_world_seed.py --build build_linux
python3 tools/scripts/test_convenience_options.py --build build_linux
python3 tools/scripts/test_field_hms.py --build build_linux
python3 tools/scripts/test_menu_gui.py --build build_linux
python3 tools/scripts/test_battle_speed.py --build build_linux
python3 tools/scripts/test_nickname_prompts.py --build build_linux
```
