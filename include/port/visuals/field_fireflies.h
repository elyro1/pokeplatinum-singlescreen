#ifndef POKEPLATINUM_FIELD_FIREFLIES_H
#define POKEPLATINUM_FIELD_FIREFLIES_H

#include "field/field_system_decl.h"

// Fireflies over a forest's clearings. Amount runs from 0 to 1 as they come
// out at dusk. Returns the number drawn.
int FieldFireflies_Draw(FieldSystem *field, float time, float amount);

#endif
