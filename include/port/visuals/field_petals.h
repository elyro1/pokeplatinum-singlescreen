#ifndef POKEPLATINUM_FIELD_PETALS_H
#define POKEPLATINUM_FIELD_PETALS_H

#include "field/field_system_decl.h"

// Petals and pollen over Floaroma's flowers. Gusts lift the petals, and so
// does the player walking through. Night runs from 0 to 1. Returns the number
// drawn.
int FieldPetals_Draw(FieldSystem *field, float time, float night);

#endif
