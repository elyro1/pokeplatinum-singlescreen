#ifndef POKEPLATINUM_DUAL_SLOT_ENCOUNTERS_H
#define POKEPLATINUM_DUAL_SLOT_ENCOUNTERS_H

#include "overlay006/wild_encounters.h"

// The inserted GBA game: a real cartridge, else today's game with gbaSlotAllGames, else VERSION_NONE.
int DualSlotEncounters_GetGBAVersion(void);
// That game's slot 8 and 9 species, or NULL for VERSION_NONE.
const int *DualSlotEncounters_GetPair(const WildEncounters *encounterData, int version);
void WildEncounters_ReplaceDualSlotEncounters(const WildEncounters *encounterData, const BOOL param1, int *param2, int *param3);

#endif // POKEPLATINUM_DUAL_SLOT_ENCOUNTERS_H
