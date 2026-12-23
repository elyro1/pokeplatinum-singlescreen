#ifndef POKEPLATINUM_FIELD_CAVE_H
#define POKEPLATINUM_FIELD_CAVE_H

#include "field/field_system_decl.h"

// Water dripping from a cave's ceiling, and dust in the light that falls in
// through its exits. sun runs from 0 at night to 1 by day. Returns the number
// of particles drawn.
int FieldCave_Draw(FieldSystem *field, float time, float sun);

#endif
