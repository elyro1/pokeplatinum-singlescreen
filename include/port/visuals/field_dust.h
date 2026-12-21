#ifndef POKEPLATINUM_FIELD_DUST_H
#define POKEPLATINUM_FIELD_DUST_H

#include <nitro/types.h>

#include "field/field_system_decl.h"
#include "port/visuals/field_visuals.h"

typedef struct FieldDust {
    int weather;
    float progress, intensity, gust, drift;
} FieldDust;

void FieldDust_Update(FieldDust *dust, BOOL continuous, int weather, float time, float delta);
void FieldDust_Begin(const FieldDust *dust, FieldSystem *field, const FieldEnvironment *visible, float night);
int FieldDust_Draw(const FieldDust *dust, FieldSystem *field, float time, float night);

#endif
