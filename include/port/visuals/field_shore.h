#ifndef POKEPLATINUM_FIELD_SHORE_H
#define POKEPLATINUM_FIELD_SHORE_H

#include "field/field_system_decl.h"

// Waves on Sinnoh's coasts: they break on rocks and cliffs and wash up the
// beaches. Storm runs from 0 to 1. Returns the number of splashes and washes
// drawn.
int FieldShore_Draw(FieldSystem *field, float time, float storm);

#endif
