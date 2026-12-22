#ifndef POKEPLATINUM_PORT_GAMEPLAY_STARTER_RANDOMIZER_H
#define POKEPLATINUM_PORT_GAMEPLAY_STARTER_RANDOMIZER_H

#include <nitro/types.h>

#include "savedata.h"

// randomizedStarters: each starter type (grass, fire, water) uses the line of one generation (1-4),
// chosen from the run's seed (world_seed.h). VAR_PLAYER_STARTER
// keeps the Sinnoh species, so scripts that branch on it (rival teams, gifts) work unchanged.

// The generation (1-4) used for a starter type: 0 grass, 1 fire, 2 water.
u8 StarterRandomizer_GenerationFor(u32 seed, int type);
// Maps a Turtwig/Chimchar/Piplup line species to its counterpart for this seed.
// Other species are returned unchanged.
u16 StarterRandomizer_MapSpeciesForSeed(u32 seed, u16 species);
// As above for the loaded run, and only while randomizedStarters is on.
u16 StarterRandomizer_MapSpecies(SaveData *saveData, u16 species);

#endif
