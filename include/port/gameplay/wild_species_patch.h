#ifndef POKEPLATINUM_PORT_GAMEPLAY_WILD_SPECIES_PATCH_H
#define POKEPLATINUM_PORT_GAMEPLAY_WILD_SPECIES_PATCH_H

#include <nitro/types.h>

#include "overlay006/wild_encounters.h"

// missingWildSpecies: puts Pokemon that Platinum has no wild slot for (Stunky, Glameow, Clamperl,
// Trapinch, Misdreavus, Murkrow and their evolutions) into duplicate or common slots of some tables.
// archiveID is the table's pl_enc_data member. Slots that no longer hold the retail species are left alone.
void WildSpeciesPatch_Apply(WildEncounters *data, u32 archiveID);

#endif
