#ifndef POKEPLATINUM_FIELD_LAND_MODEL_H
#define POKEPLATINUM_FIELD_LAND_MODEL_H

#include <nnsys.h>

// In world units from the northwest corner of the 512x512 chunk of land.
typedef struct {
    float x, y, z;
    float u, v; // In texels
} FieldLandPoint;

typedef void (*FieldLandVisitor)(void *user, const char *material, const FieldLandPoint points[3]);

// Calls back for every triangle of a chunk's land model, by its land data ID.
void FieldLandModel_Visit(int land, FieldLandVisitor visit, void *user);

// The same for a prop's model, with the points as they are in it.
void FieldLandModel_VisitProp(const NNSG3dResMdl *model, FieldLandVisitor visit, void *user);

void FieldLandModel_ShakeTree(NNSG3dRS *state, const VecFx32 *tree, float shift);

#endif
