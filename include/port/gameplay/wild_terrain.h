#ifndef POKEPLATINUM_PORT_WILD_TERRAIN_H
#define POKEPLATINUM_PORT_WILD_TERRAIN_H

#include <nitro/types.h>

#include "field/field_system_decl.h"

#define WILD_PATH_STEPS 6

typedef struct WildPath {
    int x, z;
    u8 facing;
    u8 length;
    u8 directions[WILD_PATH_STEPS];
} WildPath;

enum WildPathTile {
    WILD_TILE_BLOCKED,
    WILD_TILE_OPEN,
    WILD_TILE_TARGET, // Approach the neighbouring tile and face this one.
};

typedef enum WildPathTile (*WildPathProbe)(void *user, int x, int z);

enum WildCover {
    WILD_COVER_NONE,
    WILD_COVER_TREE,
    WILD_COVER_CLIFF,
};

BOOL WildTerrain_IsTreeMaterial(const char *material);
// Called only for a loaded tile with solid collision.
enum WildCover WildTerrain_Cover(FieldSystem *field, int x, int z);
BOOL WildTerrain_Find(int x, int z, WildPathProbe probe, void *user, WildPath *result);
// Stand as close as possible to a gathering point, leaving the centre free.
BOOL WildTerrain_Approach(int x, int z, int targetX, int targetZ, WildPathProbe probe, void *user, WildPath *result);

#endif
