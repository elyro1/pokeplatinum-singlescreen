#ifndef POKEPLATINUM_FIELD_LEAVES_H
#define POKEPLATINUM_FIELD_LEAVES_H

#include "field/field_system_decl.h"

// Leaves that gusts lift out of tall grass or, in a forest, that drop from
// the trees. Returns the number drawn.
int FieldLeaves_Draw(FieldSystem *field, float time, BOOL forest);

struct WildForage;
struct WildPlay;
int FieldLeaves_DrawForage(FieldSystem *field, const struct WildForage *visit);
int FieldLeaves_DrawPlay(FieldSystem *field, const struct WildPlay *play);
int FieldLeaves_DrawNests(FieldSystem *field);
int FieldLeaves_DrawAccents(FieldSystem *field);

#endif
