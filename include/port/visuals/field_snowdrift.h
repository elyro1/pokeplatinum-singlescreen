#ifndef POKEPLATINUM_FIELD_SNOWDRIFT_H
#define POKEPLATINUM_FIELD_SNOWDRIFT_H

#include "field/field_system_decl.h"

// Loose snow in the snow areas: gusts lift glittering powder off the ground
// and the treetops, and now and then a load of snow slides off a tree. There is
// less of both while snow is falling. Strength fades it out, from 1 to 0, as a
// blizzard moves in. Returns the number of drifts and slides drawn.
int FieldSnowdrift_Draw(FieldSystem *field, float time, float night, BOOL snowing, float strength);

#endif
