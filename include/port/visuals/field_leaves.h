#ifndef POKEPLATINUM_FIELD_LEAVES_H
#define POKEPLATINUM_FIELD_LEAVES_H

#include "field/field_system_decl.h"

// Leaves that gusts lift out of tall grass or, in a forest, that drop from
// the trees. Returns the number drawn.
int FieldLeaves_Draw(FieldSystem *field, float time, BOOL forest);

#endif
