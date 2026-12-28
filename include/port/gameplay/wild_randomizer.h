#ifndef POKEPLATINUM_PORT_WILD_RANDOMIZER_H
#define POKEPLATINUM_PORT_WILD_RANDOMIZER_H

#include <nitro/types.h>

#include "overlay006/wild_encounters.h"

#include "pokedex.h"

// randomizedWildEncounters: each Gen 1-4 species stands for another of similar base stat total, fixed per save by
// the seed (world_seed.h). Legendaries, mythicals, Unown and the save's three starter lines keep their own species. The
// mapping is a permutation, so the Pokedex can show each species the areas of the one it replaces. A common early
// grass slot always offers a learner of Cut, Surf, Strength, Rock Smash, Waterfall and Rock Climb.

#define WILD_RANDOMIZER_NO_LEVEL 0

// The replacement for species, evolved or devolved to fit level (WILD_RANDOMIZER_NO_LEVEL keeps its stage).
// Returns species unchanged while the option is off.
u16 WildRandomizer_MapSpecies(u16 species, u8 level);
// WildRandomizer_MapSpecies for the current save whether or not randomizedWildEncounters is on (randomizedTrainers).
u16 WildRandomizer_MapSpeciesAlways(u16 species, u8 level);
// The species whose areas the Pokedex shows for species.
u16 WildRandomizer_SourceSpecies(u16 species);
// Rewrites every slot of a zone's table (grass, timed, swarm, radar, GBA, surf and rods).
void WildRandomizer_ApplyToTable(WildEncounters *data);
// While the option is on the Pokedex shows the National Dex, though the game's flag still waits for Rowan.
BOOL WildRandomizer_ShowsNationalDex(const Pokedex *pokedex);
// Rowan's National Dex check: with the option on, the Hall of Fame stands in for seeing every Sinnoh Pokemon.
BOOL WildRandomizer_LocalDexCountsAsComplete(BOOL gameCompleted);

// The above without the config and save lookups, for tests.
#define WILD_RANDOMIZER_STARTER_SPECIES 9
u16 WildRandomizer_MapSpeciesForSeed(u32 seed, const u16 *starters, u16 species, u8 level);
u16 WildRandomizer_SourceSpeciesForSeed(u32 seed, const u16 *starters, u16 species);
u16 WildRandomizer_FitToLevel(u32 seed, u16 species, u8 level);
// The base stat total; 0 for the legendaries and others that are never shuffled.
u16 WildRandomizer_Strength(u16 species);
// Bit n set when an early grass slot offers a learner of HM0(n+1) (or a non-trade evolution of one does).
u8 WildRandomizer_EarlyHMCoverage(u32 seed, const u16 *starters);

#define WILD_RANDOMIZER_REQUIRED_HMS 0xED // Cut, Surf, Strength, Rock Smash, Waterfall, Rock Climb

#endif
