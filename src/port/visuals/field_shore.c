#include "port/visuals/field_shore.h"

#include <stdlib.h>
#include <string.h>

#include "constants/field/map_tile_behaviors.h"
#include "constants/heap.h"
#include "constants/narc.h"
#include "generated/map_headers.h"

#include "field/field_system_sub2_t.h"
#include "overlay005/texture_resource_manager.h"
#include "port/visuals/field_land_model.h"

#include "field_tumbling.h"
#include "heap.h"
#include "narc.h"

#include "res/graphics/battle/particles/battle_particles.naix"

#define CHUNK_LIMIT 12
#define CHUNK_TILES 32
#define ROCK_LIMIT  64
#define SURF_LIMIT  128
#define SEA_LEVEL   FIELD_SEA_LEVEL
#define LAND_LEVEL  16

enum TileKind {
    TILE_PLAIN,
    TILE_ROCK,
    TILE_SURF, // Plus the index of its heights.
};

typedef struct {
    float x, z; // The middle, from the chunk's corner.
} Rock;

typedef struct {
    int land; // Land data ID plus one; 0 for an unused entry.
    int rockCount, surfCount;
    Rock rocks[ROCK_LIMIT];
    u8 kinds[CHUNK_TILES][CHUNK_TILES];
    u8 tops[CHUNK_TILES][CHUNK_TILES]; // The highest ground at a tile's middle.
    // How high the beach slope lies in each texel, in sixteenths.
    u8 heights[SURF_LIMIT][16][16];
} ShoreChunk;

static ShoreChunk sChunks[CHUNK_LIMIT];
static int sNextChunk;

static float Side(FieldLandPoint a, FieldLandPoint b, float x, float z)
{
    return (b.x - a.x) * (z - a.z) - (b.z - a.z) * (x - a.x);
}

static void AddSurf(ShoreChunk *chunk, const FieldLandPoint p[3])
{
    float area = Side(p[0], p[1], p[2].x, p[2].z);
    if (fabsf(area) < 1) {
        return;
    }
    int left = (int)fmaxf(fminf(fminf(p[0].x, p[1].x), p[2].x), 0), right = (int)fminf(fmaxf(fmaxf(p[0].x, p[1].x), p[2].x), 512);
    int top = (int)fmaxf(fminf(fminf(p[0].z, p[1].z), p[2].z), 0), bottom = (int)fminf(fmaxf(fmaxf(p[0].z, p[1].z), p[2].z), 512);
    for (int z = top; z < bottom; z++) {
        for (int x = left; x < right; x++) {
            float a = Side(p[1], p[2], x + 0.5f, z + 0.5f) / area, b = Side(p[2], p[0], x + 0.5f, z + 0.5f) / area, c = 1 - a - b;
            if (a < 0 || b < 0 || c < 0) {
                continue;
            }
            u8 *kind = &chunk->kinds[z / 16][x / 16];
            if (*kind < TILE_SURF) {
                if (chunk->surfCount == SURF_LIMIT) {
                    return;
                }
                *kind = TILE_SURF + chunk->surfCount++;
            }
            chunk->heights[*kind - TILE_SURF][z % 16][x % 16] = (u8)fminf((a * p[0].y + b * p[1].y + c * p[2].y) * 8, 255);
        }
    }
}

static void AddTop(ShoreChunk *chunk, const FieldLandPoint p[3])
{
    float area = Side(p[0], p[1], p[2].x, p[2].z);
    if (fabsf(area) < 1) {
        return;
    }
    int left = (int)fmaxf(fminf(fminf(p[0].x, p[1].x), p[2].x) / 16, 0), right = (int)fminf(fmaxf(fmaxf(p[0].x, p[1].x), p[2].x) / 16, CHUNK_TILES - 1);
    int top = (int)fmaxf(fminf(fminf(p[0].z, p[1].z), p[2].z) / 16, 0), bottom = (int)fminf(fmaxf(fmaxf(p[0].z, p[1].z), p[2].z) / 16, CHUNK_TILES - 1);
    for (int z = top; z <= bottom; z++) {
        for (int x = left; x <= right; x++) {
            float a = Side(p[1], p[2], x * 16 + 8, z * 16 + 8) / area, b = Side(p[2], p[0], x * 16 + 8, z * 16 + 8) / area, c = 1 - a - b;
            if (a >= 0 && b >= 0 && c >= 0) {
                float height = fminf(a * p[0].y + b * p[1].y + c * p[2].y, 255);
                chunk->tops[z][x] = (u8)fmaxf(chunk->tops[z][x], height);
            }
        }
    }
}

static void VisitShore(void *user, const char *material, const FieldLandPoint points[3])
{
    ShoreChunk *chunk = user;
    AddTop(chunk, points);
    if (strncmp(material, "hamabe", 6) == 0) {
        AddSurf(chunk, points);
        return;
    }
    if (strncmp(material, "searock", 7) != 0) {
        return;
    }
    float left = fminf(fminf(points[0].x, points[1].x), points[2].x), right = fmaxf(fmaxf(points[0].x, points[1].x), points[2].x);
    float back = fminf(fminf(points[0].z, points[1].z), points[2].z), front = fmaxf(fmaxf(points[0].z, points[1].z), points[2].z);
    float bottom = fminf(fminf(points[0].y, points[1].y), points[2].y);
    Rock rock = { (left + right) / 2, (back + front) / 2 };
    // Rivers have these rocks too, higher up.
    if (bottom > SEA_LEVEL + 2 || chunk->rockCount == ROCK_LIMIT) {
        return;
    }
    // Each is a rectangle of two triangles.
    for (int i = 0; i < chunk->rockCount; i++) {
        if (fabsf(chunk->rocks[i].x - rock.x) < 4 && fabsf(chunk->rocks[i].z - rock.z) < 4) {
            return;
        }
    }
    chunk->rocks[chunk->rockCount++] = rock;
    for (int i = 0; i < 4; i++) {
        int x = (int)floorf(rock.x / 16) - i % 2, z = (int)floorf(rock.z / 16) - i / 2;
        if (x >= 0 && x < CHUNK_TILES && z >= 0 && z < CHUNK_TILES && chunk->kinds[z][x] == TILE_PLAIN) {
            chunk->kinds[z][x] = TILE_ROCK;
        }
    }
}

// How rough the sea is, 0 inland. Rivers and ponds share its tiles.
static float MapSurf(int map)
{
    switch (map) {
    case MAP_HEADER_ROUTE_223:
    case MAP_HEADER_ROUTE_224:
    case MAP_HEADER_ROUTE_226:
    case MAP_HEADER_ROUTE_230:
    case MAP_HEADER_SUNYSHORE_CITY:
    case MAP_HEADER_IRON_ISLAND:
    case MAP_HEADER_SEABREAK_PATH:
    case MAP_HEADER_FLOWER_PARADISE:
    case MAP_HEADER_POKEMON_LEAGUE:
        return 1;
    case MAP_HEADER_ROUTE_213:
    case MAP_HEADER_ROUTE_219:
    case MAP_HEADER_ROUTE_220:
    case MAP_HEADER_ROUTE_221:
    case MAP_HEADER_ROUTE_222:
    case MAP_HEADER_PASTORIA_CITY:
    case MAP_HEADER_FULLMOON_ISLAND:
    case MAP_HEADER_NEWMOON_ISLAND:
        return 0.85f;
    case MAP_HEADER_FIGHT_AREA:
        return 0.6f;
    // Sheltered water.
    case MAP_HEADER_ROUTE_218:
    case MAP_HEADER_SNOWPOINT_CITY:
        return 0.4f;
    case MAP_HEADER_CANALAVE_CITY:
        return 0.25f;
    default:
        return 0;
    }
}

BOOL FieldShore_IsCoast(int map)
{
    return MapSurf(map) > 0;
}

static float ChunkSurf(const FieldSystem *field, int chunkX, int chunkZ)
{
    int width = MapMatrix_GetWidth(field->mapMatrix), height = MapMatrix_GetHeight(field->mapMatrix);
    if (chunkX < 0 || chunkZ < 0 || chunkX >= width || chunkZ >= height) {
        return 0;
    }
    return MapSurf(MapMatrix_GetMapHeaderIDAtIndex(field->mapMatrix, chunkX + chunkZ * width));
}

// NULL away from the coast.
static const ShoreChunk *GetChunk(const FieldSystem *field, int chunkX, int chunkZ)
{
    if (ChunkSurf(field, chunkX, chunkZ) <= 0) {
        return NULL;
    }
    int land = MapMatrix_GetLandDataIDByIndex(chunkX + chunkZ * MapMatrix_GetWidth(field->mapMatrix), field->mapMatrix);
    for (int i = 0; i < CHUNK_LIMIT; i++) {
        if (sChunks[i].land == land + 1) {
            return &sChunks[i];
        }
    }
    ShoreChunk *chunk = &sChunks[sNextChunk];
    sNextChunk = (sNextChunk + 1) % CHUNK_LIMIT;
    memset(chunk, 0, sizeof(*chunk));
    chunk->land = land + 1;
    FieldLandModel_Visit(land, VisitShore, chunk);
    return chunk;
}

static int FloorDivide(int a, int b)
{
    return a >= 0 ? a / b : -((-a + b - 1) / b);
}

static const u8 (*SurfHeights(const FieldSystem *field, int x, int z))[16]
{
    const ShoreChunk *chunk = GetChunk(field, FloorDivide(x, CHUNK_TILES), FloorDivide(z, CHUNK_TILES));
    if (!chunk) {
        return NULL;
    }
    int kind = chunk->kinds[z % CHUNK_TILES][x % CHUNK_TILES];
    return kind >= TILE_SURF ? chunk->heights[kind - TILE_SURF] : NULL;
}

static BOOL IsRock(const FieldSystem *field, int x, int z)
{
    const ShoreChunk *chunk = GetChunk(field, FloorDivide(x, CHUNK_TILES), FloorDivide(z, CHUNK_TILES));
    return chunk && chunk->kinds[z % CHUNK_TILES][x % CHUNK_TILES] == TILE_ROCK;
}

static u32 Seed(int x, int z, int n)
{
    return ((u32)x * 0x3c6ef372u ^ (u32)z * 0x510e527fu) + (u32)n * 0x9e3779b9u;
}

typedef struct {
    FieldSystem *field;
    Vec3 origin, right, up, light;
    float time, storm;
} Scene;

static GXRgb Lit(const Scene *scene, float r, float g, float b)
{
    int red = Shade(r * scene->light.x), green = Shade(g * scene->light.y), blue = Shade(b * scene->light.z);
    return GX_RGB(red, green, blue);
}

static void BeginOpaque(int id, float opacity)
{
    int alpha = (int)(opacity * 31 + 0.5f);
    SIM_SetFieldEffect(0, 0);
    G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, id, alpha < 1 ? 1 : alpha, GX_POLYGON_ATTR_MISC_FOG);
}

// ---------------------------------------------------------------------------
// Waves breaking on rocks and cliffs

#define SWELL_SECONDS 4.6f
#define BURST_SECONDS 3.4f
#define PLUME_SECONDS 0.95f
#define GRAVITY       95.0f

// Brine's column of spray: this is its left half, the right one mirrors it.
#define PLUME_TEXTURE 2
#define PLUME_WIDTH   6
#define PLUME_HEIGHT  16

static float sPlume[PLUME_HEIGHT][PLUME_WIDTH];
static int sPlumeState; // 0 not loaded, 1 ready, -1 unreadable.

static BOOL LoadPlume(void)
{
    if (sPlumeState) {
        return sPlumeState > 0;
    }
    sPlumeState = -1;
    u32 size = NARC_GetMemberSizeByIndexPair(NARC_INDEX_WAZAEFFECT__EFFECTDATA__WAZA_PARTICLE, brine_spa);
    u8 *spa = NARC_AllocAndReadWholeMemberByIndexPair(NARC_INDEX_WAZAEFFECT__EFFECTDATA__WAZA_PARTICLE, brine_spa, HEAP_ID_FIELD1);
    if (!spa) {
        return FALSE;
    }
    u32 offset = size >= 0x20 ? Read32(spa, 0x18) : size;
    for (int i = 0; i < PLUME_TEXTURE && offset < size && size - offset >= 32; i++) {
        u32 next = Read32(spa, offset + 28);
        offset = next < 32 || next > size - offset ? size : offset + next;
    }
    // 16x32, A5I3. Only the opacity matters; the spray is all white.
    if (offset < size && size - offset >= 32 + 16 * 32 && (Read32(spa, offset + 4) & 0xfff) == (GX_TEXFMT_A5I3 | 1 << 4 | 2 << 8)) {
        const u8 *texels = spa + offset + 32;
        for (int y = 0; y < PLUME_HEIGHT; y++) {
            for (int x = 0; x < PLUME_WIDTH; x++) {
                const u8 *texel = &texels[y * 2 * 16 + 4 + x * 2];
                sPlume[y][x] = ((texel[0] >> 3) + (texel[1] >> 3) + (texel[16] >> 3) + (texel[17] >> 3)) / 124.0f;
            }
        }
        sPlumeState = 1;
    }
    Heap_Free(spa);
    return sPlumeState > 0;
}

typedef struct {
    Vec3 center; // At the water.
    float radiusX, radiusZ; // What the wave breaks on.
    float heading, spread; // The side it hits.
    float size, age;
    u32 seed;
} Burst;

static Vec3 BurstEdge(const Burst *burst, float angle, float scale)
{
    return (Vec3) { burst->center.x + scale * burst->radiusX * cosf(angle), burst->center.y, burst->center.z + scale * burst->radiusZ * sinf(angle) };
}

static void Texel(const Scene *scene, Vec3 base, float x, float y, float width, float height)
{
    const Vec3 *right = &scene->right, *up = &scene->up;
    Vec3 center = { base.x + x * right->x + y * up->x, base.y + x * right->y + y * up->y, base.z + x * right->z + y * up->z };
    WorldQuad(&scene->origin, center, (Vec3) { right->x * width, right->y * width, right->z * width }, (Vec3) { up->x * height, up->y * height, up->z * height });
}

// A sheet of water shooting up, then falling back and breaking apart.
static void DrawPlume(const Scene *scene, Vec3 base, float size, float age, u32 seed)
{
    float u = age / PLUME_SECONDS;
    if (u <= 0 || u >= 1) {
        return;
    }
    float tall = fmaxf(1.4f * size, 0.6f);
    float reach = PLUME_HEIGHT * tall * (1 - powf(fabsf(2 * powf(u, 0.62f) - 1), 2.2f));
    float worn = 0.16f + 0.95f * Smooth(0.30f, 1, u), narrow = 1 / fmaxf(0.55f, fminf(size, 1.25f));
    int half = (int)(PLUME_WIDTH / narrow + 0.5f);
    for (int shade = 0; shade < 3; shade++) {
        static const float shades[3][3] = { { 17, 25, 31 }, { 25, 30, 31 }, { 31, 31, 31 } };
        G3_Color(Lit(scene, shades[shade][0], shades[shade][1], shades[shade][2]));
        for (int y = 0; y < (int)reach; y++) {
            int row = (int)((reach - 1 - y) / tall);
            for (int x = -half; x < half && row < PLUME_HEIGHT; x++) {
                int column = PLUME_WIDTH - 1 - (int)((x < 0 ? -x - 1 : x) * narrow);
                if (column < 0) {
                    continue;
                }
                // Each clump of water gives way in its own time.
                float grain = Random(seed + (u32)(x + 32) * 31 + (u32)row * 977, 1);
                float body = sPlume[row][column] - worn * (0.35f + 0.9f * grain);
                if (body <= 0 || (body > 0.42f ? 2 : body > 0.18f ? 1
                                                                  : 0)
                        != shade) {
                    continue;
                }
                Texel(scene, base, x + 0.5f, y + 0.5f, 0.5f, 0.5f);
            }
        }
    }
}

static void DrawBurst(const Scene *scene, const Burst *burst, int id)
{
    float age = burst->age, size = burst->size;
    if (size > 0.45f && age < PLUME_SECONDS + 0.4f) {
        BeginOpaque(id, 1);
        G3_Begin(GX_BEGIN_QUADS);
        // The wave wraps around, so the sides go up a moment later.
        int plumes = burst->spread > 0.5f ? 3 : 1;
        for (int i = 0; i < plumes; i++) {
            static const float turns[3] = { 0, -0.75f, 0.8f }, delays[3] = { 0, 0.10f, 0.17f }, sizes[3] = { 1, 0.62f, 0.55f };
            float angle = burst->heading + burst->spread * turns[i] + 0.3f * (Random(burst->seed, 40 + i) - 0.5f);
            DrawPlume(scene, BurstEdge(burst, angle, 1.04f), size * sizes[i], age - delays[i], burst->seed + (u32)i * 7919);
        }
        G3_End();
    }

    // Drops fly on out of it and are carried off by the wind.
    int drops = (int)(burst->spread > 0.5f ? 30 * size : 12 * size);
    if (size > 0.2f && age < 1.8f) {
        BeginOpaque(id, 1);
        G3_Begin(GX_BEGIN_QUADS);
        for (int i = 0; i < drops; i++) {
            u32 seed = burst->seed + (u32)i * 0x2f0b4c47u;
            float flown = age - 0.16f * Random(seed, 1);
            float speed = (36 + 52 * Random(seed, 2)) * sqrtf(size);
            float height = speed * flown - 0.5f * GRAVITY * flown * flown;
            if (flown < 0 || height < 0) {
                continue;
            }
            float angle = burst->heading + burst->spread * 2 * (Random(seed, 3) - 0.5f);
            Vec3 p = BurstEdge(burst, angle, 1.02f);
            float out = (4 + 15 * Random(seed, 4)) * flown;
            p.x += out * cosf(angle) - (9 + 14 * scene->storm) * flown * flown;
            p.z += out * sinf(angle);
            p.y += height;
            if (Random(seed, 5) < 0.55f) {
                G3_Color(Lit(scene, 31, 31, 31));
            } else {
                G3_Color(Lit(scene, 20, 27, 31));
            }
            // Stretched while it is fast.
            float fall = fabsf(speed - GRAVITY * flown);
            Texel(scene, p, 0, 0, 0.5f, fall > 32 && Random(seed, 6) < 0.6f ? 1 : 0.5f);
        }
        G3_End();
    }

    // Fine mist hangs over it a little longer.
    if (size > 0.5f && age < 2) {
        for (int i = 0; i < 3; i++) {
            u32 seed = burst->seed + (u32)i * 0x1b873593u;
            float u = (age - 0.12f - 0.1f * i) / 1.6f;
            if (u <= 0 || u >= 1) {
                continue;
            }
            Vec3 p = BurstEdge(burst, burst->heading + burst->spread * (Random(seed, 1) - 0.5f), 1);
            float radius = (5 + 9 * powf(u, 0.6f)) * sqrtf(size);
            p.x -= (14 + 20 * scene->storm) * u + 3 * Random(seed, 2);
            p.y += size * (7 + 7 * Random(seed, 3)) * Smooth(0, 0.5f, u) + 3;
            SIM_SetFieldEffect(1, (0.15f + 0.12f * scene->storm) * Smooth(0, 0.12f, u) * (1 - Smooth(0.25f, 1, u)));
            G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, id + 1 + i, 30, GX_POLYGON_ATTR_MISC_FOG);
            G3_Color(Lit(scene, 28, 31, 31));
            G3_Begin(GX_BEGIN_QUADS);
            Texel(scene, p, 0, 0, radius, radius * 0.8f);
            G3_End();
        }
    }

    // Foam spreads over the water and dissolves, on the pixel grid.
    int patches = (int)((burst->spread > 0.5f ? 46 : 20) * (0.45f + 0.6f * size));
    float spread = Smooth(0, 1, powf(age / BURST_SECONDS, 0.55f));
    for (int pass = 0; pass < 2; pass++) {
        BeginOpaque(id + 4 + pass, pass ? 0.55f : 0.95f);
        G3_Color(pass ? Lit(scene, 20, 28, 31) : Lit(scene, 29, 31, 31));
        G3_Begin(GX_BEGIN_QUADS);
        for (int i = 0; i < patches; i++) {
            u32 seed = burst->seed + (u32)i * 0x6a09e667u;
            float life = 0.35f + 0.65f * Random(seed, 1), worn = age / (BURST_SECONDS * life);
            // Bright foam thins to a pale film before it is gone.
            if (worn >= 1 || (worn > 0.5f) != pass) {
                continue;
            }
            float angle = burst->heading + (burst->spread + 0.4f) * 2 * ((i + Random(seed, 2)) / patches - 0.5f);
            Vec3 p = BurstEdge(burst, angle, 1.02f);
            // Most of it rides on the ring that runs outwards, the rest trails.
            float trail = i % 3 == 0 ? Random(seed, 3) : 0.86f + 0.14f * Random(seed, 3);
            float out = 1 + 11 * trail * spread * (0.4f + 0.6f * size);
            float x = floorf(p.x + out * cosf(angle)), z = floorf(p.z + out * sinf(angle));
            // Along the ring, so it reads as a line.
            float along = (1 - 0.5f * worn) * (1 + 2.5f * Random(seed, 4));
            float length = 1 + floorf(along * fabsf(sinf(angle))), depth = 1 + floorf(along * fabsf(cosf(angle)));
            WorldQuad(&scene->origin, (Vec3) { x + length / 2, p.y + 0.3f, z + depth / 2 }, (Vec3) { length / 2, 0, 0 }, (Vec3) { 0, 0, depth / 2 });
        }
        G3_End();
    }
}

// Swells cross the sea towards -x, the way the wind blows, and somewhat to
// the north. Tells how long ago the last one got here, and which it was.
static float SwellAge(const Scene *scene, float x, float z, float jitter, int *swell)
{
    float phase = scene->time / SWELL_SECONDS + x / 430 + z / 760 + jitter;
    *swell = (int)floorf(phase);
    return (phase - *swell) * SWELL_SECONDS;
}

static float SwellSize(const Scene *scene, float surf, u32 seed, float rare)
{
    float size = Random(seed, 50);
    // Most only slosh around the foot.
    size = size > rare - 0.3f * scene->storm ? 0.6f + 0.65f * (size - rare) / (1 - rare) : 0.2f + 0.2f * size;
    return size * surf * (1 + 0.35f * scene->storm);
}

static int DrawRocks(const Scene *scene, int left, int top, int right, int bottom)
{
    int drawn = 0;
    for (int chunkZ = FloorDivide(top, CHUNK_TILES); chunkZ <= FloorDivide(bottom, CHUNK_TILES); chunkZ++) {
        for (int chunkX = FloorDivide(left, CHUNK_TILES); chunkX <= FloorDivide(right, CHUNK_TILES); chunkX++) {
            const ShoreChunk *chunk = GetChunk(scene->field, chunkX, chunkZ);
            float surf = ChunkSurf(scene->field, chunkX, chunkZ);
            for (int i = 0; chunk && i < chunk->rockCount; i++) {
                float x = chunkX * 512 + chunk->rocks[i].x, z = chunkZ * 512 + chunk->rocks[i].z;
                Vec3 center = { x, SEA_LEVEL, z };
                if (!PointVisible(scene->field, center)) {
                    continue;
                }
                int swell;
                u32 place = Seed((int)x, (int)z, 0);
                float age = SwellAge(scene, x, z, 0.14f * Random(place, 1), &swell);
                if (age >= BURST_SECONDS) {
                    continue;
                }
                u32 seed = Seed((int)x, (int)z, swell);
                // The art leans back from its front edge. This circle meets
                // its waterline as seen from the camera.
                center.z -= 6;
                Burst burst = { center, 16, 18, 0.9f + 0.7f * (Random(seed, 51) - 0.5f), 1.1f, SwellSize(scene, surf, seed, 0.45f), age, seed };
                DrawBurst(scene, &burst, 4 + drawn % 7 * 6);
                drawn++;
            }
        }
    }
    return drawn;
}

static BOOL IsOpenSea(const Scene *scene, int x, int z)
{
    return TileBehavior(scene->field, x, z) == TILE_BEHAVIOR_WATER_SEA && !IsRock(scene->field, x, z)
        && !TerrainCollisionManager_CheckCollision(scene->field, x, z);
}

// Many blocked tiles are just open water at the edge of a route.
static BOOL IsCliff(const Scene *scene, int x, int z)
{
    const ShoreChunk *chunk = GetChunk(scene->field, FloorDivide(x, CHUNK_TILES), FloorDivide(z, CHUNK_TILES));
    return chunk && chunk->kinds[z % CHUNK_TILES][x % CHUNK_TILES] == TILE_PLAIN && chunk->tops[z % CHUNK_TILES][x % CHUNK_TILES] > SEA_LEVEL + 6
        && TerrainCollisionManager_CheckCollision(scene->field, x, z);
}

static int DrawCliffs(const Scene *scene, int left, int top, int right, int bottom)
{
    int drawn = 0;
    for (int z = top; z <= bottom; z++) {
        for (int x = left; x <= right; x++) {
            float surf = ChunkSurf(scene->field, FloorDivide(x, CHUNK_TILES), FloorDivide(z, CHUNK_TILES));
            if (surf <= 0 || !IsOpenSea(scene, x, z)) {
                continue;
            }
            // The swell comes from the southeast, so it hits walls to the
            // north and west. Those are also the ones in view.
            BOOL north = IsCliff(scene, x, z - 1), west = IsCliff(scene, x - 1, z);
            if (!north && !west) {
                continue;
            }
            Vec3 center = { x * 16 + 8, SEA_LEVEL, z * 16 + 8 };
            int swell;
            u32 place = Seed(x, z, 77);
            float age = SwellAge(scene, center.x, center.z, 0.1f * Random(place, 1), &swell);
            if (age >= BURST_SECONDS) {
                continue;
            }
            u32 seed = Seed(x, z, swell + 4096);
            if (Random(seed, 52) > 0.6f + 0.3f * scene->storm) {
                continue;
            }
            float height;
            if (!PointVisible(scene->field, center) || !GroundHeight(scene->field, center.x, center.z, SEA_LEVEL, &height) || height > SEA_LEVEL + 2) {
                continue;
            }
            Burst burst = { center, 7, 7, 0, 0.45f, 0.75f * SwellSize(scene, surf, seed, 0.72f), age, seed };
            // Its middle is on the wall, at a random spot along it.
            float along = 12 * (Random(seed, 53) - 0.5f);
            if (north && !(west && Random(seed, 54) < 0.5f)) {
                burst.center.x += along;
                burst.center.z -= 12;
                burst.heading = TAU / 4;
            } else {
                burst.center.z += along;
                burst.center.x -= 12;
            }
            DrawBurst(scene, &burst, 4 + drawn % 7 * 6);
            drawn++;
        }
    }
    return drawn;
}

// ---------------------------------------------------------------------------
// Waves washing up the beaches

// The game's own surf runs a few texels up and down, everywhere alike. It
// peaks between its steps 3 and 4 of 8. These waves ride in on it, and run
// further up the sand in some places than in others.
#define SURF_STEPS   8
#define SURF_SECONDS (80 / 30.0f)
// How far the slope's own water reaches, from the edge of the flat sand.
#define SURF_REST         -5.0f
#define NO_BEACH          -100
#define TILE_CACHE_WIDTH  64
#define TILE_CACHE_HEIGHT 32
#define RUN_LIMIT         2048

static struct {
    int beat;
    float step;
} sSurf;

// Beach tiles, as distances up the beach in quarters: above 0 on the flat
// sand, below on the slope.
typedef struct {
    int x, z;
    const MapMatrix *matrix;
    int land;
    BOOL beach;
    s8 reach[16][16];
} BeachTile;

static BeachTile sBeach[TILE_CACHE_HEIGHT][TILE_CACHE_WIDTH];

enum WashLayer {
    WASH_NONE,
    WASH_DAMP,
    WASH_WET,
    WASH_SOAKED,
    WASH_FILM,
    WASH_LACE,
    WASH_FOAM,
    WASH_LAYERS,
};

typedef struct {
    float x, z;
    float heights[4]; // Clockwise from the northwest corner.
    int length;
} WashRun;

static WashRun sRuns[WASH_LAYERS][RUN_LIMIT];
static int sRunCount[WASH_LAYERS];

static BOOL IsSandTile(const Scene *scene, int x, int z)
{
    return TileBehavior(scene->field, x, z) == TILE_BEHAVIOR_SAND && !SurfHeights(scene->field, x, z);
}

static const BeachTile *GetBeach(const Scene *scene, int x, int z)
{
    BeachTile *tile = &sBeach[z & (TILE_CACHE_HEIGHT - 1)][x & (TILE_CACHE_WIDTH - 1)];
    const MapMatrix *matrix = scene->field->mapMatrix;
    int land = 1 + MapMatrix_GetLandDataIDByIndex(x / CHUNK_TILES + z / CHUNK_TILES * MapMatrix_GetWidth(matrix), matrix);
    if (tile->x == x && tile->z == z && tile->matrix == matrix && tile->land == land) {
        return tile;
    }
    *tile = (BeachTile) { .x = x, .z = z, .matrix = matrix, .land = land };
    BOOL slope = SurfHeights(scene->field, x, z) != NULL;
    if (!slope && !IsSandTile(scene, x, z)) {
        return tile;
    }
    BOOL facing[9];
    for (int i = 0; i < 9; i++) {
        int nx = x + i % 3 - 1, nz = z + i / 3 - 1;
        facing[i] = i != 4 && (slope ? IsSandTile(scene, nx, nz) : SurfHeights(scene->field, nx, nz) != NULL);
        tile->beach |= facing[i];
    }
    for (int i = 0; tile->beach && i < 256; i++) {
        float px = i % 16 + 0.5f, pz = i / 16 + 0.5f, best = 30;
        for (int k = 0; k < 9; k++) {
            if (!facing[k]) {
                continue;
            }
            float dx = k % 3 == 0 ? px : k % 3 == 2 ? 16 - px
                                                    : 0,
                  dz = k / 3 == 0 ? pz : k / 3 == 2 ? 16 - pz
                                                    : 0;
            best = fminf(best, sqrtf(dx * dx + dz * dz));
        }
        tile->reach[i / 16][i % 16] = (s8)((slope ? -best : best) * 4);
    }
    return tile;
}

// How far up the beach a beat's wave gets here.
static float WaveReach(float surf, float storm, int x, int z, int beat)
{
    // Smooth over a few tiles along the shore, new each time.
    float fx = x / 5.0f, fz = z / 5.0f, cellX = floorf(fx), cellZ = floorf(fz);
    float u = Smooth(0, 1, fx - cellX), v = Smooth(0, 1, fz - cellZ), value[4];
    for (int i = 0; i < 4; i++) {
        value[i] = Random(Seed((int)cellX + i % 2, (int)cellZ + i / 2, beat), 60);
    }
    float noise = (value[0] + (value[1] - value[0]) * u) * (1 - v) + (value[2] + (value[3] - value[2]) * u) * v;
    float set = 0.5f + 0.5f * sinf(beat * 0.9f);
    return SURF_REST + (22 * noise - 6 + 4 * set) * surf + 5 * storm;
}

// The height where four texels meet.
static float CornerHeight(const u8 (*heights)[16], int column, int row)
{
    if (!heights) {
        return LAND_LEVEL;
    }
    int left = column > 0 ? column - 1 : 0, right = column < 16 ? column : 15, above = row > 0 ? row - 1 : 0, below = row < 16 ? row : 15;
    return (heights[above][left] + heights[above][right] + heights[below][left] + heights[below][right]) / 32.0f;
}

static void AddRun(enum WashLayer layer, const u8 (*heights)[16], int x, int z, int column, int row, int length)
{
    if (layer == WASH_NONE || sRunCount[layer] == RUN_LIMIT) {
        return;
    }
    sRuns[layer][sRunCount[layer]++] = (WashRun) {
        .x = x * 16 + column,
        .z = z * 16 + row,
        .heights = {
            CornerHeight(heights, column, row),
            CornerHeight(heights, column + length, row),
            CornerHeight(heights, column + length, row + 1),
            CornerHeight(heights, column, row + 1),
        },
        .length = length,
    };
}

static BOOL WashTile(const Scene *scene, int x, int z, float surf)
{
    const BeachTile *tile = GetBeach(scene, x, z);
    if (!tile->beach) {
        return FALSE;
    }
    // This wave and the two before, whose damp sand still shows.
    float corners[3][4], highest = SURF_REST;
    for (int k = 0; k < 3; k++) {
        for (int i = 0; i < 4; i++) {
            corners[k][i] = WaveReach(surf, scene->storm, x + i % 2, z + i / 2, sSurf.beat - k);
            highest = fmaxf(highest, corners[k][i]);
        }
    }
    if (highest < SURF_REST + 1.5f || !PointVisible(scene->field, (Vec3) { x * 16 + 8, LAND_LEVEL, z * 16 + 8 })) {
        return FALSE;
    }
    const u8(*heights)[16] = SurfHeights(scene->field, x, z);
    float step = sSurf.step;
    // In with a rush, back at leisure.
    float rush = Smooth(1.2f, 3.5f, step), ebb = Smooth(3.7f, 7.7f, step);
    // The waterline in the game's own art at each step.
    static const float lines[SURF_STEPS] = { -5, -4, -3.5f, -5.5f, -6.5f, -7, -7, -6 };
    float line = lines[(int)step % SURF_STEPS];
    float scallopX[16], scallopZ[16];
    for (int i = 0; i < 16; i++) {
        scallopX[i] = sinf((x * 16 + i) * TAU / 19 + sSurf.beat * 2.1f);
        scallopZ[i] = sinf((z * 16 + i) * TAU / 23 + sSurf.beat * 1.3f);
    }
    for (int row = 0; row < 16; row++) {
        enum WashLayer current = WASH_NONE;
        int start = 0;
        for (int column = 0; column <= 16; column++) {
            enum WashLayer layer = WASH_NONE;
            if (column < 16) {
                float reach = tile->reach[row][column] / 4.0f - 1.3f * (scallopX[column] + scallopZ[row]) * 0.8f;
                float u = (column + 0.5f) / 16, v = (row + 0.5f) / 16, peak[3];
                for (int k = 0; k < 3; k++) {
                    peak[k] = (corners[k][0] * (1 - u) + corners[k][1] * u) * (1 - v) + (corners[k][2] * (1 - u) + corners[k][3] * u) * v;
                }
                float top = fmaxf(peak[0], SURF_REST), front = SURF_REST + (top - SURF_REST) * rush * (1 - ebb);
                if (reach > line && reach <= highest + 1) {
                    if (top > SURF_REST + 1.5f && reach <= front) {
                        float behind = front - reach, grain = Random(Seed(x * 16 + column, z * 16 + row, sSurf.beat), 61);
                        // The edge is solid going in and tears coming back.
                        // Bubbles streak the water behind it.
                        layer = behind < 1.6f && grain > 0.75f * ebb ? WASH_FOAM : grain < (0.30f - 0.02f * behind) * (1 - ebb) + 0.05f ? WASH_LACE
                                                                                                                                        : WASH_FILM;
                    } else {
                        float damp = 0;
                        for (int k = 0; k < 3; k++) {
                            if (reach <= peak[k] && (k > 0 || step > 3.5f)) {
                                damp = fmaxf(damp, 1 - ((step - 3.5f) / SURF_STEPS + k) / 1.75f);
                            }
                        }
                        layer = damp > 0.62f ? WASH_SOAKED : damp > 0.34f ? WASH_WET
                            : damp > 0.08f                                ? WASH_DAMP
                                                                          : WASH_NONE;
                    }
                }
            }
            // Short ones on the slope, to follow its bends.
            if (layer != current || column == 16 || (heights && column - start == 4)) {
                AddRun(current, heights, x, z, start, row, column - start);
                current = layer;
                start = column;
            }
        }
    }
    return TRUE;
}

static void DrawWash(const Scene *scene)
{
    static const struct {
        float color[3], opacity;
    } layers[WASH_LAYERS] = {
        [WASH_DAMP] = { { 15, 14, 11 }, 0.13f },
        [WASH_WET] = { { 15, 14, 12 }, 0.24f },
        [WASH_SOAKED] = { { 14, 15, 16 }, 0.36f },
        [WASH_FILM] = { { 13, 22, 31 }, 0.58f },
        [WASH_LACE] = { { 23, 29, 31 }, 0.80f },
        [WASH_FOAM] = { { 31, 31, 31 }, 0.97f },
    };
    for (int layer = WASH_DAMP; layer < WASH_LAYERS; layer++) {
        if (sRunCount[layer] == 0) {
            continue;
        }
        BeginOpaque(48 + layer, layers[layer].opacity);
        G3_Color(Lit(scene, layers[layer].color[0], layers[layer].color[1], layers[layer].color[2]));
        G3_Begin(GX_BEGIN_QUADS);
        for (int i = 0; i < sRunCount[layer]; i++) {
            const WashRun *run = &sRuns[layer][i];
            const Vec3 *origin = &scene->origin;
            for (int corner = 0; corner < 4; corner++) {
                WorldVertex(origin, run->x + (corner == 1 || corner == 2 ? run->length : 0), run->heights[corner] + 0.5f, run->z + (corner >= 2));
            }
        }
        G3_End();
    }
}

static int DrawBeaches(const Scene *scene, int left, int top, int right, int bottom)
{
    float step = -1;
    if (scene->field->unk_04) {
        step = TextureResourceManager_GetAnimationStep(scene->field->unk_04->unk_10, "hamabe");
    }
    if (step < 0) {
        step = fmodf(scene->time / SURF_SECONDS, 1) * SURF_STEPS;
    }
    if (step < sSurf.step) {
        sSurf.beat = (sSurf.beat + 1) & 0xffff;
    }
    sSurf.step = step;

    memset(sRunCount, 0, sizeof(sRunCount));
    int drawn = 0;
    for (int z = top; z <= bottom; z++) {
        for (int x = left; x <= right; x++) {
            float surf = ChunkSurf(scene->field, FloorDivide(x, CHUNK_TILES), FloorDivide(z, CHUNK_TILES));
            if (surf > 0) {
                drawn += WashTile(scene, x, z, surf);
            }
        }
    }
    DrawWash(scene);
    return drawn;
}

int FieldShore_Draw(FieldSystem *field, float time, float storm)
{
    const VecFx32 *player = PlayerAvatar_GetPos(field->playerAvatar);
    int tileX = (int)floorf(player->x / (16.0f * FX32_ONE)), tileZ = (int)floorf(player->z / (16.0f * FX32_ONE)), side = ViewSideTiles(field);
    int left = tileX - side, top = tileZ - 14, right = tileX + side, bottom = tileZ + 11;
    BOOL coast = FALSE;
    for (int z = FloorDivide(top, CHUNK_TILES); z <= FloorDivide(bottom, CHUNK_TILES); z++) {
        for (int x = FloorDivide(left, CHUNK_TILES); x <= FloorDivide(right, CHUNK_TILES); x++) {
            coast |= ChunkSurf(field, x, z) > 0;
        }
    }
    if (!coast || !LoadPlume()) {
        return 0;
    }
    const MtxFx43 *camera = NNS_G3dGlbGetCameraMtx();
    Scene scene = {
        .field = field,
        .right = { camera->_00 / (float)FX32_ONE, camera->_10 / (float)FX32_ONE, camera->_20 / (float)FX32_ONE },
        .up = { camera->_01 / (float)FX32_ONE, camera->_11 / (float)FX32_ONE, camera->_21 / (float)FX32_ONE },
        .light = AreaLight(field),
        .time = time,
        .storm = storm,
    };
    scene.origin = BeginWorldParticles(field);
    int drawn = DrawBeaches(&scene, left, top, right, bottom);
    drawn += DrawCliffs(&scene, left, top, right, bottom);
    drawn += DrawRocks(&scene, left, top, right, bottom);
    EndWorldParticles();
    return drawn;
}
