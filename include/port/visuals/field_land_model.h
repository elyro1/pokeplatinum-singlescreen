#ifndef POKEPLATINUM_FIELD_LAND_MODEL_H
#define POKEPLATINUM_FIELD_LAND_MODEL_H

// In world units from the northwest corner of the 512x512 chunk of land.
typedef struct {
    float x, y, z;
} FieldLandPoint;

typedef void (*FieldLandVisitor)(void *user, const char *material, const FieldLandPoint points[3]);

// Calls back for every triangle of a chunk's land model, by its land data ID.
void FieldLandModel_Visit(int land, FieldLandVisitor visit, void *user);

#endif
