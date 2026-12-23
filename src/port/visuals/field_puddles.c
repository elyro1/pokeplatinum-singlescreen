#include "port/visuals/field_puddles.h"

#include <math.h>
#include <simulator/sim.h>
#include <string.h>

#include "field/field_system.h"
#include "port/visuals/field_land_model.h"
#include "port/visuals/field_visuals.h"

#include "map_matrix.h"
#include "player_avatar.h"

#define CHUNK_TILES 32
#define CHUNK_UNITS 512
#define CHUNK_CELLS (CHUNK_UNITS / SIM_PUDDLE_CELL)
#define TILE_CELLS  (16 / SIM_PUDDLE_CELL)
// Chunks whose ground is known: those shown and their neighbors.
#define GROUND_LIMIT 24

typedef struct {
    int land; // Land data ID plus one; 0 for an unused entry.
    u8 tiles[CHUNK_TILES][CHUNK_TILES];
} PuddleGround;

static PuddleGround sGrounds[GROUND_LIMIT];
static int sNextGround;

typedef struct {
    const MapMatrix *matrix;
    int chunkX, chunkZ, land;
    BOOL filled;
    u8 depth[CHUNK_CELLS][CHUNK_CELLS];
} PuddleChunk;

static PuddleChunk sSlots[SIM_PUDDLE_CHUNKS_Z][SIM_PUDDLE_CHUNKS_X];

static float Side(const FieldLandPoint *a, const FieldLandPoint *b, float x, float z)
{
    return (b->x - a->x) * (z - a->z) - (b->z - a->z) * (x - a->x);
}

// Marks the tiles whose middle lies on level ground that holds water.
static void VisitGround(void *user, const char *material, const FieldLandPoint points[3])
{
    PuddleGround *ground = user;
    const FieldNightMaterialInfo *info = FieldVisuals_NightMaterial(material, -1, -1);
    if (!info || info->role != FIELD_NIGHT_MATERIAL_PUDDLE_GROUND) {
        return;
    }
    float low = fminf(points[0].y, fminf(points[1].y, points[2].y));
    float high = fmaxf(points[0].y, fmaxf(points[1].y, points[2].y));
    if (high - low > 1) {
        return;
    }
    float left = fminf(points[0].x, fminf(points[1].x, points[2].x)), right = fmaxf(points[0].x, fmaxf(points[1].x, points[2].x));
    float top = fminf(points[0].z, fminf(points[1].z, points[2].z)), bottom = fmaxf(points[0].z, fmaxf(points[1].z, points[2].z));
    for (int z = (int)fmaxf(top / 16, 0); z < CHUNK_TILES && z * 16 < bottom; z++) {
        for (int x = (int)fmaxf(left / 16, 0); x < CHUNK_TILES && x * 16 < right; x++) {
            // Just off the middle, which the triangles' long edges cross.
            float centerX = x * 16 + 8, centerZ = z * 16 + 7.5f;
            float a = Side(&points[0], &points[1], centerX, centerZ);
            float b = Side(&points[1], &points[2], centerX, centerZ);
            float c = Side(&points[2], &points[0], centerX, centerZ);
            if ((a >= 0 && b >= 0 && c >= 0) || (a <= 0 && b <= 0 && c <= 0)) {
                ground->tiles[z][x] = TRUE;
            }
        }
    }
}

static const PuddleGround *GetGround(int land)
{
    for (int i = 0; i < GROUND_LIMIT; i++) {
        if (sGrounds[i].land == land + 1) {
            return &sGrounds[i];
        }
    }
    PuddleGround *ground = &sGrounds[sNextGround];
    sNextGround = (sNextGround + 1) % GROUND_LIMIT;
    memset(ground, 0, sizeof(*ground));
    ground->land = land + 1;
    FieldLandModel_Visit(land, VisitGround, ground);
    return ground;
}

static int LandAt(const MapMatrix *matrix, int chunkX, int chunkZ)
{
    int width = MapMatrix_GetWidth(matrix), height = MapMatrix_GetHeight(matrix);
    if (chunkX < 0 || chunkZ < 0 || chunkX >= width || chunkZ >= height) {
        return -1;
    }
    int land = MapMatrix_GetLandDataIDByIndex(chunkX + chunkZ * width, matrix);
    return land == 0xffff ? -1 : land;
}

static float Hash(int x, int z)
{
    u32 value = (u32)x * 0x9e3779b9u ^ (u32)z * 0x85ebca6bu;
    value ^= value >> 16;
    value *= 0x7feb352du;
    value ^= value >> 15;
    value *= 0x846ca68bu;
    value ^= value >> 16;
    return (value >> 8) / 16777216.0f;
}

static float Noise(float x, float z)
{
    int cellX = (int)floorf(x), cellZ = (int)floorf(z);
    float u = x - cellX, v = z - cellZ;
    u = u * u * (3 - 2 * u);
    v = v * v * (3 - 2 * v);
    float top = Hash(cellX, cellZ) * (1 - u) + Hash(cellX + 1, cellZ) * u;
    float bottom = Hash(cellX, cellZ + 1) * (1 - u) + Hash(cellX + 1, cellZ + 1) * u;
    return top * (1 - v) + bottom * v;
}

static void FillChunk(const MapMatrix *matrix, int chunkX, int chunkZ, int land, u8 depth[CHUNK_CELLS][CHUNK_CELLS])
{
    memset(depth, 0, CHUNK_CELLS * CHUNK_CELLS);
    if (land < 0) {
        return;
    }
    // The ground of this chunk with a border of one tile, since a puddle
    // may run on into the next chunk but not onto grass.
    static u8 tiles[CHUNK_TILES + 2][CHUNK_TILES + 2];
    for (int z = 0; z < CHUNK_TILES + 2; z++) {
        for (int x = 0; x < CHUNK_TILES + 2; x++) {
            int stepX = x == 0 ? -1 : x > CHUNK_TILES, stepZ = z == 0 ? -1 : z > CHUNK_TILES;
            int neighbor = stepX || stepZ ? LandAt(matrix, chunkX + stepX, chunkZ + stepZ) : land;
            tiles[z][x] = neighbor >= 0 && GetGround(neighbor)->tiles[(z + CHUNK_TILES - 1) % CHUNK_TILES][(x + CHUNK_TILES - 1) % CHUNK_TILES];
        }
    }
    for (int tileZ = 0; tileZ < CHUNK_TILES; tileZ++) {
        for (int tileX = 0; tileX < CHUNK_TILES; tileX++) {
            if (!tiles[tileZ + 1][tileX + 1]) {
                continue;
            }
            for (int z = 0; z < TILE_CELLS; z++) {
                for (int x = 0; x < TILE_CELLS; x++) {
                    float localX = (x + 0.5f) * SIM_PUDDLE_CELL, localZ = (z + 0.5f) * SIM_PUDDLE_CELL;
                    // The distance to the nearest ground of another kind.
                    float edge = 16;
                    for (int i = 0; i < 9; i++) {
                        int dx = i % 3 - 1, dz = i / 3 - 1;
                        if (tiles[tileZ + 1 + dz][tileX + 1 + dx]) {
                            continue;
                        }
                        float awayX = dx < 0 ? localX : (dx > 0 ? 16 - localX : 0);
                        float awayZ = dz < 0 ? localZ : (dz > 0 ? 16 - localZ : 0);
                        edge = fminf(edge, sqrtf(awayX * awayX + awayZ * awayZ));
                    }
                    float worldX = chunkX * CHUNK_UNITS + tileX * 16 + localX, worldZ = chunkZ * CHUNK_UNITS + tileZ * 16 + localZ;
                    // Hollows, wider than they are deep on the screen.
                    float hollow = 0.50f * Noise(worldX / 37, worldZ / 26) + 0.38f * Noise(worldX / 18 + 40, worldZ / 13) + 0.12f * Noise(worldX / 7, worldZ / 6 + 90);
                    // Ragged where it would run along the tiles' straight edge.
                    float ragged = edge - 7 * Noise(worldX / 9 + 70, worldZ / 8);
                    float shore = fminf(fmaxf(ragged / 7, 0), 1);
                    float value = (hollow - 0.30f) / 0.52f * (0.25f + 0.75f * shore);
                    if (edge < 1.5f) {
                        value = 0;
                    }
                    depth[tileZ * TILE_CELLS + z][tileX * TILE_CELLS + x] = (u8)(fminf(fmaxf(value, 0), 1) * 255);
                }
            }
        }
    }
}

static int Modulo(int value, int count)
{
    return (value % count + count) % count;
}

void FieldPuddles_Update(FieldSystem *field)
{
    const VecFx32 *player = PlayerAvatar_GetPos(field->playerAvatar);
    // A view is wider than it is deep: three chunks across, two down.
    int firstX = (int)floorf(player->x / (float)FX32_ONE / CHUNK_UNITS) - 1;
    int firstZ = (int)floorf(player->z / (float)FX32_ONE / CHUNK_UNITS - 0.5f);
    for (int i = 0; i < SIM_PUDDLE_CHUNKS_X * SIM_PUDDLE_CHUNKS_Z; i++) {
        int chunkX = firstX + i % SIM_PUDDLE_CHUNKS_X, chunkZ = firstZ + i / SIM_PUDDLE_CHUNKS_X;
        int slotX = Modulo(chunkX, SIM_PUDDLE_CHUNKS_X), slotZ = Modulo(chunkZ, SIM_PUDDLE_CHUNKS_Z);
        int land = LandAt(field->mapMatrix, chunkX, chunkZ);
        PuddleChunk *slot = &sSlots[slotZ][slotX];
        if (slot->filled && slot->matrix == field->mapMatrix && slot->chunkX == chunkX && slot->chunkZ == chunkZ && slot->land == land) {
            continue;
        }
        slot->filled = TRUE;
        slot->matrix = field->mapMatrix;
        slot->chunkX = chunkX;
        slot->chunkZ = chunkZ;
        slot->land = land;
        FillChunk(field->mapMatrix, chunkX, chunkZ, land, slot->depth);
        SIM_SetFieldPuddles(slotX, slotZ, slot->depth[0]);
    }
}

float FieldPuddles_Depth(float x, float z)
{
    int chunkX = (int)floorf(x / CHUNK_UNITS), chunkZ = (int)floorf(z / CHUNK_UNITS);
    const PuddleChunk *slot = &sSlots[Modulo(chunkZ, SIM_PUDDLE_CHUNKS_Z)][Modulo(chunkX, SIM_PUDDLE_CHUNKS_X)];
    if (!slot->filled || slot->chunkX != chunkX || slot->chunkZ != chunkZ) {
        return 0;
    }
    int cellX = (int)((x - chunkX * CHUNK_UNITS) / SIM_PUDDLE_CELL), cellZ = (int)((z - chunkZ * CHUNK_UNITS) / SIM_PUDDLE_CELL);
    return slot->depth[cellZ][cellX] / 255.0f;
}
