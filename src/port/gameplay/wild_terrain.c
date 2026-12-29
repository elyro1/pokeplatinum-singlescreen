#include "port/gameplay/wild_terrain.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "constants/field/map.h"
#include "constants/map_object.h"

#include "field/field_system.h"
#include "overlay005/land_data.h"
#include "port/visuals/field_land_model.h"

#include "map_matrix.h"

// Mark the footprint of trees and cliff faces once per land model. Only tiles
// with solid collision can provide cover, even where branches overhang a path.
typedef struct CoverChunk {
    int land; // ID plus one, zero for an unused slot
    u32 trees[MAP_TILES_COUNT_Z];
    u32 cliffs[MAP_TILES_COUNT_Z];
} CoverChunk;

BOOL WildTerrain_IsTreeMaterial(const char *material)
{
    return strncmp(material, "tree", 4) == 0 || strncmp(material, "conttree", 8) == 0;
}

static void VisitCover(void *user, const char *material, const FieldLandPoint points[3])
{
    CoverChunk *chunk = user;
    u32 *rows;
    if (WildTerrain_IsTreeMaterial(material)) {
        rows = chunk->trees;
    } else if (strstr(material, "cliff") || strstr(material, "criff")) {
        rows = chunk->cliffs;
    } else {
        return;
    }
    float left = points[0].x, right = left, top = points[0].z, bottom = top;
    for (int i = 1; i < 3; i++) {
        left = fminf(left, points[i].x);
        right = fmaxf(right, points[i].x);
        top = fminf(top, points[i].z);
        bottom = fmaxf(bottom, points[i].z);
    }
    const int size = MAP_OBJECT_TILE_SIZE / FX32_ONE;
    for (int z = (int)fmaxf(0, top / size); z < MAP_TILES_COUNT_Z && z <= bottom / size; z++) {
        for (int x = (int)fmaxf(0, left / size); x < MAP_TILES_COUNT_X && x <= right / size; x++) {
            rows[z] |= 1u << x;
        }
    }
}

enum WildCover WildTerrain_Cover(FieldSystem *field, int x, int z)
{
    static CoverChunk chunks[8];
    static int next;
    x -= LandDataManager_GetOffsetTileX(field->landDataMan);
    z -= LandDataManager_GetOffsetTileZ(field->landDataMan);
    int index = x / MAP_TILES_COUNT_X + z / MAP_TILES_COUNT_Z * MapMatrix_GetWidth(field->mapMatrix);
    int land = MapMatrix_GetLandDataIDByIndex(index, field->mapMatrix);
    if (land == INVALID_LAND_DATA_ID) {
        return WILD_COVER_NONE;
    }
    CoverChunk *chunk = NULL;
    for (int i = 0; i < NELEMS(chunks); i++) {
        if (chunks[i].land == land + 1) {
            chunk = &chunks[i];
            break;
        }
    }
    if (chunk == NULL) {
        chunk = &chunks[next];
        next = (next + 1) % NELEMS(chunks);
        *chunk = (CoverChunk) { .land = land + 1 };
        FieldLandModel_Visit(land, VisitCover, chunk);
    }
    u32 mask = 1u << (x % MAP_TILES_COUNT_X);
    int row = z % MAP_TILES_COUNT_Z;
    if (chunk->trees[row] & mask) {
        return WILD_COVER_TREE;
    }
    return chunk->cliffs[row] & mask ? WILD_COVER_CLIFF : WILD_COVER_NONE;
}

// Breadth first, including the tile we're already on. The extra ring is
// probed for a target but never walked on.
static BOOL FindPath(int x, int z, WildPathProbe probe, void *user, WildPath *result, BOOL approach, int targetX, int targetZ)
{
    static const s8 dx[MAX_DIR] = { 0, 0, -1, 1 };
    static const s8 dz[MAX_DIR] = { -1, 1, 0, 0 };
    enum {
        RADIUS = WILD_PATH_STEPS + 1,
        WIDTH = 2 * RADIUS + 1
    };
    typedef struct Node {
        s8 x, z;
        u8 distance, parent, dir;
    } Node;
    Node queue[WIDTH * WIDTH] = { 0 };
    u8 seen[WIDTH][WIDTH] = { 0 };
    if (probe(user, x, z) != WILD_TILE_OPEN) {
        return FALSE;
    }
    seen[RADIUS][RADIUS] = TRUE;
    int count = 1, best = -1, facing = DIR_NORTH, nearest = 0;
    for (int i = 0; i < count; i++) {
        const Node *node = &queue[i];
        if (approach) {
            // A lamp can be across paving, or the centre occupied by another
            // gathering member. Breadth first breaks ties by shortest walk.
            int tx = targetX - (x + node->x), tz = targetZ - (z + node->z);
            int distance = abs(tx) + abs(tz);
            if (best < 0 || distance < nearest) {
                best = i;
                nearest = distance;
                facing = abs(tx) > abs(tz) ? (tx < 0 ? DIR_WEST : DIR_EAST) : (tz > 0 ? DIR_SOUTH : DIR_NORTH);
                if (distance <= 1) {
                    break;
                }
            }
            if (node->distance == WILD_PATH_STEPS) {
                continue;
            }
        }
        for (int dir = DIR_NORTH; dir <= DIR_EAST; dir++) {
            int nx = node->x + dx[dir], nz = node->z + dz[dir];
            if (seen[RADIUS + nz][RADIUS + nx]) {
                continue;
            }
            seen[RADIUS + nz][RADIUS + nx] = TRUE;
            enum WildPathTile tile = probe(user, x + nx, z + nz);
            if (!approach && tile == WILD_TILE_TARGET) {
                best = i;
                facing = dir;
                break;
            }
            if (tile == WILD_TILE_OPEN && node->distance < WILD_PATH_STEPS) {
                queue[count++] = (Node) { nx, nz, node->distance + 1, i, dir };
            }
        }
        if (!approach && best >= 0) {
            break;
        }
    }
    if (best < 0) {
        return FALSE;
    }
    result->x = x + queue[best].x;
    result->z = z + queue[best].z;
    result->facing = facing;
    result->length = queue[best].distance;
    for (int j = best; j != 0; j = queue[j].parent) {
        result->directions[queue[j].distance - 1] = queue[j].dir;
    }
    return TRUE;
}

BOOL WildTerrain_Find(int x, int z, WildPathProbe probe, void *user, WildPath *result)
{
    return FindPath(x, z, probe, user, result, FALSE, 0, 0);
}

BOOL WildTerrain_Approach(int x, int z, int targetX, int targetZ, WildPathProbe probe, void *user, WildPath *result)
{
    return FindPath(x, z, probe, user, result, TRUE, targetX, targetZ);
}
