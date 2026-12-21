#ifndef POKEPLATINUM_FIELD_RAIN_H
#define POKEPLATINUM_FIELD_RAIN_H

#include <nitro/types.h>

#include "field/field_system_decl.h"
#include "port/visuals/field_visuals.h"

typedef struct FieldRain {
    float progress, heavy, thunder;
    float intensity, storm, wind, drift, fall;
} FieldRain;

BOOL FieldRain_Enabled(const FieldSystem *field);
void FieldRain_Update(FieldRain *rain, BOOL continuous, int weather, float time, float delta);
void FieldRain_Begin(const FieldRain *rain, FieldSystem *field, const FieldEnvironment *visible, float night);
int FieldRain_Draw(const FieldRain *rain, FieldSystem *field, float time, float night);

#endif
