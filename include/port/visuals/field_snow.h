#ifndef POKEPLATINUM_FIELD_SNOW_H
#define POKEPLATINUM_FIELD_SNOW_H

#include <nitro/types.h>

#include "field/field_system_decl.h"

typedef struct FieldSnow {
    BOOL active;
    float progress, storm;
    float drift, fall;
} FieldSnow;

BOOL FieldSnow_Enabled(const FieldSystem *field);
float FieldSnow_Gust(float time);
void FieldSnow_Update(FieldSnow *snow, BOOL continuous, BOOL blizzard, float time, float delta);
void FieldSnow_Begin(const FieldSnow *snow, FieldSystem *field, float time, float night);
int FieldSnow_Draw(const FieldSnow *snow, FieldSystem *field, float time, float night);

#endif
