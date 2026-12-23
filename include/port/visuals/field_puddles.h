#ifndef POKEPLATINUM_FIELD_PUDDLES_H
#define POKEPLATINUM_FIELD_PUDDLES_H

#include <nitro/types.h>

#include "field/field_system_decl.h"

// Lays out the puddles of the land around the player and hands them to the
// renderer. Call once per rainy field frame; only new land costs anything.
void FieldPuddles_Update(FieldSystem *field);
// How deep a puddle can get at a world position, 0 (never one) to 1. A puddle
// covers what is deeper than 1 minus how far the rain has filled them.
float FieldPuddles_Depth(float x, float z);

#endif
