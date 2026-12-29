#ifndef POKEPLATINUM_FIELD_RAIN_H
#define POKEPLATINUM_FIELD_RAIN_H

#include <nitro/types.h>

#include "field/field_system_decl.h"
#include "port/visuals/field_visuals.h"

typedef struct FieldRain {
    float progress, heavy, thunder;
    float intensity, storm, wind, drift, fall;
} FieldRain;

static inline float FieldRain_PuddleFill(const FieldRain *rain, float wetness)
{
    return wetness * (0.50f + 0.10f * rain->storm);
}

void FieldRain_Update(FieldRain *rain, BOOL continuous, int weather, float time, float delta);
void FieldRain_Begin(const FieldRain *rain, FieldSystem *field, const FieldEnvironment *visible, float night);
// The puddles, while the ground is wet: it dries more slowly than the rain
// stops.
void FieldRain_BeginGround(const FieldRain *rain, FieldSystem *field, float wetness, float time, float night);
// The weather task's lightning, 0 to 1, for as long as it repeats it.
void FieldRain_SetLightning(float strength);
int FieldRain_Draw(const FieldRain *rain, FieldSystem *field, float time, float night);

#endif
