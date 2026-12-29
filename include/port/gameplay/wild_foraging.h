#ifndef POKEPLATINUM_PORT_WILD_FORAGING_H
#define POKEPLATINUM_PORT_WILD_FORAGING_H

#include <nitro/types.h>

#include "field/field_system_decl.h"

#include "berry_patches.h"

enum WildForager {
    WILD_FORAGER_NONE,
    WILD_FORAGER_BERRIES,
    WILD_FORAGER_TREES, // Also shakes ordinary trees.
};

typedef struct WildForage {
    int x, z; // The plant, one tile ahead of the forager
    int ground;
    int facing;
    int berry; // Tag number, or zero for a forest tree
    BOOL forYoung;
    int age; // Sixtieths of a second, negative on the way there
} WildForage;

#define WILD_FORAGE_IMPACT 24
#define WILD_FORAGE_EAT    78
#define WILD_FORAGE_PICKUP 90
#define WILD_FORAGE_END    156

enum WildForager WildForaging_Interest(int species);
BOOL WildForaging_IsRipe(const BerryPatch *patch);
const BerryPatch *WildForaging_FindRipePatch(FieldSystem *field, int x, int z, int y, int radius);
float WildForaging_Shake(int age);

#endif
