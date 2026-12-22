#ifndef POKEPLATINUM_FIELD_CANOPY_H
#define POKEPLATINUM_FIELD_CANOPY_H

#include <nitro/types.h>

#include "field/field_system_decl.h"

// Whether light through the canopy replaces the game's flat forest overlay.
BOOL FieldCanopy_Enabled(const FieldSystem *field);
void FieldCanopy_Begin(FieldSystem *field, float hour, float night);
void FieldCanopy_Draw(FieldSystem *field, float hour, float night);
// Restores the game's fog, which FieldCanopy_Begin turns off.
void FieldCanopy_End(FieldSystem *field);

#endif
