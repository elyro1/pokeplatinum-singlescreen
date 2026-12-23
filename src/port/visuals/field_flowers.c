#include "port/visuals/field_flowers.h"

#include <math.h>
#include <string.h>

#include "generated/map_headers.h"

#include "field/field_system.h"
#include "port/visuals/field_land_model.h"

#include "map_matrix.h"

// The town has two chunks of land and the meadow four.
#define CHUNK_LIMIT 8
#define CHUNK_TILES 32

typedef struct {
    int land; // Land data ID plus one; 0 for an unused entry.
    u8 flowers[CHUNK_TILES][CHUNK_TILES];
} FlowerChunk;

static FlowerChunk sChunks[CHUNK_LIMIT];
static int sNextChunk;

typedef struct {
    float x, z;
} FlowerPoint;

static enum FieldFlower MaterialFlower(const char *name)
{
    // The letter names the color: t3_fl_r_lm18. "g" is the leaves below.
    if (strncmp(name, "t3_fl_", 6) != 0) {
        return FIELD_FLOWER_NONE;
    }
    switch (name[6]) {
    case 'r':
        return FIELD_FLOWER_RED;
    case 'b':
        return FIELD_FLOWER_BLUE;
    case 'p':
        return FIELD_FLOWER_PURPLE;
    case 'y':
        return FIELD_FLOWER_YELLOW;
    default:
        return FIELD_FLOWER_NONE;
    }
}

static float Side(FlowerPoint a, FlowerPoint b, float x, float z)
{
    return (b.x - a.x) * (z - a.z) - (b.z - a.z) * (x - a.x);
}

// Marks the tiles whose flowers lie in a triangle. Points are in tiles.
static void FillTriangle(FlowerChunk *chunk, const FlowerPoint points[3], enum FieldFlower flower)
{
    float left = CHUNK_TILES, right = 0, top = CHUNK_TILES, bottom = 0;
    for (int i = 0; i < 3; i++) {
        left = fminf(left, points[i].x);
        right = fmaxf(right, points[i].x);
        top = fminf(top, points[i].z);
        bottom = fmaxf(bottom, points[i].z);
    }
    for (int z = top < 0 ? 0 : (int)top; z < CHUNK_TILES && z < bottom; z++) {
        for (int x = left < 0 ? 0 : (int)left; x < CHUNK_TILES && x < right; x++) {
            // Just off the middle, which the triangles' long edges cross.
            float centerX = x + 0.5f, centerZ = z + 0.47f;
            float a = Side(points[0], points[1], centerX, centerZ);
            float b = Side(points[1], points[2], centerX, centerZ);
            float c = Side(points[2], points[0], centerX, centerZ);
            if ((a >= 0 && b >= 0 && c >= 0) || (a <= 0 && b <= 0 && c <= 0)) {
                chunk->flowers[z][x] = flower;
            }
        }
    }
}

static void VisitFlowers(void *user, const char *material, const FieldLandPoint points[3])
{
    enum FieldFlower flower = MaterialFlower(material);
    if (flower == FIELD_FLOWER_NONE) {
        return;
    }
    FlowerPoint tiles[3];
    for (int i = 0; i < 3; i++) {
        tiles[i] = (FlowerPoint) { points[i].x / 16, (points[i].z - FIELD_FLOWER_SOUTH) / 16 };
    }
    FillTriangle(user, tiles, flower);
}

static const FlowerChunk *GetChunk(int land)
{
    for (int i = 0; i < CHUNK_LIMIT; i++) {
        if (sChunks[i].land == land + 1) {
            return &sChunks[i];
        }
    }
    FlowerChunk *chunk = &sChunks[sNextChunk];
    sNextChunk = (sNextChunk + 1) % CHUNK_LIMIT;
    memset(chunk, 0, sizeof(*chunk));
    chunk->land = land + 1;

    FieldLandModel_Visit(land, VisitFlowers, chunk);
    return chunk;
}

enum FieldFlower FieldFlowers_AtTile(const FieldSystem *field, int tileX, int tileZ)
{
    int width = MapMatrix_GetWidth(field->mapMatrix), height = MapMatrix_GetHeight(field->mapMatrix);
    if (tileX < 0 || tileZ < 0 || tileX >= width * CHUNK_TILES || tileZ >= height * CHUNK_TILES) {
        return FIELD_FLOWER_NONE;
    }
    int index = tileX / CHUNK_TILES + tileZ / CHUNK_TILES * width;
    int map = MapMatrix_GetMapHeaderIDAtIndex(field->mapMatrix, index);
    if (map != MAP_HEADER_FLOAROMA_TOWN && map != MAP_HEADER_FLOAROMA_MEADOW) {
        return FIELD_FLOWER_NONE;
    }
    const FlowerChunk *chunk = GetChunk(MapMatrix_GetLandDataIDByIndex(index, field->mapMatrix));
    return chunk->flowers[tileZ % CHUNK_TILES][tileX % CHUNK_TILES];
}
