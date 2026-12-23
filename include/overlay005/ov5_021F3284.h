#ifndef POKEPLATINUM_OV5_021F3284_H
#define POKEPLATINUM_OV5_021F3284_H

#include "struct_decls/map_object.h"

#include "overlay005/field_effect_manager.h"

void *ov5_021F3284(FieldEffectManager *param0);
void ov5_021F32A0(void *param0);
// param1: 0 for one ring around the object, 1 to repeat it, WATER_RING_AHEAD + direction for one
// ring beside it.
#define WATER_RING_AHEAD 2
void ov5_021F331C(MapObject *param0, int param1);

#endif // POKEPLATINUM_OV5_021F3284_H
