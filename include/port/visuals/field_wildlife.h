#ifndef POKEPLATINUM_FIELD_WILDLIFE_H
#define POKEPLATINUM_FIELD_WILDLIFE_H

#include <nnsys.h>

#include "field/field_system_decl.h"
#include "port/visuals/field_visuals.h"

// Scenery only. Collect visible roofs while drawing the map props.
void FieldWildlife_Begin(FieldSystem *field, BOOL details, BOOL cave, enum FieldAtmosphereRegion region, float time);
void FieldWildlife_Home(int modelID, const NNSG3dResMdl *model, const VecFx32 *position, const VecFx32 *scale);
int FieldWildlife_Draw(BOOL calm, int weather, const VecFx32 *lights, const u8 *kinds, int count);
float FieldWildlife_Comfort(void);
float FieldWildlife_Trust(int species);
BOOL FieldWildlife_Interior(int map);

typedef struct {
    int species, index, personality;
    float confidence, encouragement;
} WildlifeMember;

int FieldWildlife_GetGroup(const FieldSystem *field, const WildlifeMember **members);

typedef struct WildlifeSighting {
    int species;
    float x, z, height;
    const char *action;
} WildlifeSighting;

int FieldWildlife_GetSightings(const FieldSystem *field, const WildlifeSighting **seen);

#endif
