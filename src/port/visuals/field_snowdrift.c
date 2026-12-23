#include "port/visuals/field_snowdrift.h"

#include <string.h>

#include "constants/field/map_tile_behaviors.h"
#include "constants/heap.h"
#include "constants/narc.h"

#include "port/visuals/field_land_model.h"

#include "field_tumbling.h"
#include "heap.h"
#include "map_header.h"
#include "narc.h"

#include "res/field/area_data/area_data.naix"
#include "res/graphics/battle/particles/battle_particles.naix"

#define CHUNK_LIMIT 12
#define CHUNK_TILES 32
#define TREE_LIMIT  320
#define DRIFT_LIMIT 48
#define SLIDE_LIMIT 12
#define GLINT_LIMIT 192

typedef struct {
    float x, y, z; // The middle of its foot, from the chunk's corner.
} Tree;

typedef struct {
    int land; // Land data ID plus one; 0 for an unused entry.
    int treeCount;
    Tree trees[TREE_LIMIT];
} TreeChunk;

static TreeChunk sChunks[CHUNK_LIMIT];
static int sNextChunk;

// Trees are stacks of slanted rectangles. The top one spans these heights
// above the ground and depths from the middle, over one tree or a whole row.
#define TREE_WIDTH      32
#define TREE_TOP_LOW    29.7f
#define TREE_TOP_HEIGHT 12.6f
#define TREE_TOP_DEPTH  18.0f
#define TREE_TOP_FRONT  2.0f

static void VisitTrees(void *user, const char *material, const FieldLandPoint points[3])
{
    if (strncmp(material, "tree2_01", 8) != 0 && strncmp(material, "conttree2_t", 11) != 0) {
        return;
    }
    TreeChunk *chunk = user;
    // Either half of a rectangle has the bounds of the whole.
    FieldLandPoint low = points[0], high = points[0];
    for (int i = 1; i < 3; i++) {
        low = (FieldLandPoint) { fminf(low.x, points[i].x), fminf(low.y, points[i].y), fminf(low.z, points[i].z) };
        high = (FieldLandPoint) { fmaxf(high.x, points[i].x), fmaxf(high.y, points[i].y), fmaxf(high.z, points[i].z) };
    }
    if (fabsf(high.y - low.y - TREE_TOP_HEIGHT) > 0.6f || fabsf(high.z - low.z - TREE_TOP_DEPTH) > 0.6f) {
        return;
    }
    int count = (int)((high.x - low.x) / TREE_WIDTH + 0.5f);
    count = count < 1 ? 1 : count;
    for (int i = 0; i < count; i++) {
        Tree tree = { low.x + (high.x - low.x) * (i + 0.5f) / count, low.y - TREE_TOP_LOW, high.z - TREE_TOP_FRONT };
        BOOL known = chunk->treeCount == TREE_LIMIT;
        for (int k = 0; k < chunk->treeCount && !known; k++) {
            known = fabsf(chunk->trees[k].x - tree.x) < 4 && fabsf(chunk->trees[k].z - tree.z) < 4;
        }
        if (!known) {
            chunk->trees[chunk->treeCount++] = tree;
        }
    }
}

// Other areas use the same trees without the snow.
static BOOL IsSnowChunk(const FieldSystem *field, int chunkX, int chunkZ)
{
    int width = MapMatrix_GetWidth(field->mapMatrix), height = MapMatrix_GetHeight(field->mapMatrix);
    if (chunkX < 0 || chunkZ < 0 || chunkX >= width || chunkZ >= height) {
        return FALSE;
    }
    int map = MapMatrix_GetMapHeaderIDAtIndex(field->mapMatrix, chunkX + chunkZ * width);
    return MapHeader_GetAreaDataArchiveID(map) == area_data_014;
}

static const TreeChunk *GetTrees(const FieldSystem *field, int chunkX, int chunkZ)
{
    if (!IsSnowChunk(field, chunkX, chunkZ)) {
        return NULL;
    }
    int land = MapMatrix_GetLandDataIDByIndex(chunkX + chunkZ * MapMatrix_GetWidth(field->mapMatrix), field->mapMatrix);
    for (int i = 0; i < CHUNK_LIMIT; i++) {
        if (sChunks[i].land == land + 1) {
            return &sChunks[i];
        }
    }
    TreeChunk *chunk = &sChunks[sNextChunk];
    sNextChunk = (sNextChunk + 1) % CHUNK_LIMIT;
    chunk->land = land + 1;
    chunk->treeCount = 0;
    FieldLandModel_Visit(land, VisitTrees, chunk);
    return chunk;
}

// Open snow, whose powder the wind can reach.
static BOOL IsLooseSnow(FieldSystem *field, int x, int z)
{
    if (x < 0 || z < 0 || !IsSnowChunk(field, x / CHUNK_TILES, z / CHUNK_TILES)) {
        return FALSE;
    }
    u8 behavior = TileBehavior(field, x, z);
    return (behavior == TILE_BEHAVIOR_NONE || TileBehavior_IsSnow(behavior) || TileBehavior_IsSnowWithShadows(behavior))
        && !TerrainCollisionManager_CheckCollision(field, x, z);
}

typedef struct {
    FieldSystem *field;
    Vec3 origin, right, up, view, light;
    float time, night, strength;
    BOOL snowing;
} Scene;

typedef struct {
    Vec3 position;
    float size;
    u32 seed;
} Glint;

static Glint sGlints[GLINT_LIMIT];
static int sGlintCount;

static GXRgb Lit(const Scene *scene, float r, float g, float b)
{
    int red = Shade(r * scene->light.x), green = Shade(g * scene->light.y), blue = Shade(b * scene->light.z);
    return GX_RGB(red, green, blue);
}

static Vec3 Offset(const Scene *scene, Vec3 p, float x, float y)
{
    const Vec3 *right = &scene->right, *up = &scene->up;
    return (Vec3) { p.x + x * right->x + y * up->x, p.y + x * right->y + y * up->y, p.z + x * right->z + y * up->z };
}

static void FacingQuad(const Scene *scene, Vec3 center, float width, float height)
{
    const Vec3 *right = &scene->right, *up = &scene->up;
    WorldQuad(&scene->origin, center, (Vec3) { right->x * width, right->y * width, right->z * width }, (Vec3) { up->x * height, up->y * height, up->z * height });
}

static void BeginOpaque(int id)
{
    SIM_SetFieldEffect(0, 0);
    G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, id, 31, GX_POLYGON_ATTR_MISC_FOG);
    G3_Begin(GX_BEGIN_QUADS);
}

static void BeginSoft(int id, float opacity, GXRgb color)
{
    SIM_SetFieldEffect(1, opacity);
    G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, id, 30, GX_POLYGON_ATTR_MISC_FOG);
    G3_Color(color);
    G3_Begin(GX_BEGIN_QUADS);
}

// White grains vanish over the snow, so half of them take its shadows' blue.
static void Grain(const Scene *scene, Vec3 p, u32 seed, float length)
{
    if (Random(seed, 90) >= scene->strength) {
        return;
    }
    float tone = Random(seed, 91);
    G3_Color(tone < 0.45f ? Lit(scene, 31, 31, 31) : tone < 0.75f ? Lit(scene, 26, 28, 31)
                                                                  : Lit(scene, 22, 25, 30));
    FacingQuad(scene, p, 0.5f * length, 0.5f);
    // Its facets catch the light as it turns, each at its own pace.
    float turn = sinf(scene->time * (2.4f + 2.2f * Random(seed, 92)) + TAU * Random(seed, 93));
    if (Random(seed, 94) < 0.34f && turn > 0.72f && sGlintCount < GLINT_LIMIT) {
        // In front of the grain itself.
        p = (Vec3) { p.x + scene->view.x, p.y + scene->view.y, p.z + scene->view.z };
        sGlints[sGlintCount++] = (Glint) { p, (turn - 0.72f) / 0.28f, seed };
    }
}

static void DrawGlints(const Scene *scene)
{
    // Ice splits the sunlight; the moon only gets a cold gleam out of it.
    static const float colors[][3] = { { 17, 26, 31 }, { 17, 26, 31 }, { 31, 27, 17 }, { 28, 22, 31 } };
    if (sGlintCount == 0) {
        return;
    }
    SIM_SetFieldEmissiveEffect(10, 1, 0.6f);
    G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, 3, 31, GX_POLYGON_ATTR_MISC_FOG);
    G3_Begin(GX_BEGIN_QUADS);
    for (int i = 0; i < sGlintCount; i++) {
        const Glint *glint = &sGlints[i];
        const float *color = colors[scene->night > 0.5f ? 0 : (int)(Random(glint->seed, 95) * 4)];
        int arms = glint->size > 0.6f ? 2 : 1;
        G3_Color(GX_RGB((int)color[0], (int)color[1], (int)color[2]));
        for (int arm = 1; arm <= arms; arm++) {
            FacingQuad(scene, Offset(scene, glint->position, arm, 0), 0.5f, 0.5f);
            FacingQuad(scene, Offset(scene, glint->position, -arm, 0), 0.5f, 0.5f);
            FacingQuad(scene, Offset(scene, glint->position, 0, arm), 0.5f, 0.5f);
            FacingQuad(scene, Offset(scene, glint->position, 0, -arm), 0.5f, 0.5f);
        }
        G3_Color(GX_RGB(31, 31, 31));
        FacingQuad(scene, glint->position, 0.5f, 0.5f);
    }
    G3_End();
}

// ---------------------------------------------------------------------------
// Powder on the wind

typedef struct {
    Vec3 start;
    float age, life, gust;
    BOOL treetop;
    u32 seed;
} Drift;

static Drift sDrifts[DRIFT_LIMIT];
static int sDriftCount;

// Where the middle of a drift has got to. It streams along level ground and
// out over any drop, sinking slowly.
static Vec3 DriftPosition(const Scene *scene, const Drift *drift, float age, float *ground)
{
    float speed = 30 + 40 * drift->gust, distance = speed * (age - 0.22f * (1 - expf(-age / 0.22f)));
    float heading = 0.45f * (Random(drift->seed, 1) - 0.4f);
    Vec3 p = drift->start;
    p.x -= distance;
    p.z += heading * distance + 2.5f * sinf(1.7f * age + TAU * Random(drift->seed, 2));
    if (!GroundHeight(scene->field, p.x, p.z, scene->origin.y, ground)) {
        *ground = drift->start.y;
    }
    p.y = fmaxf(drift->start.y - 7 * age, fminf(*ground, drift->start.y));
    return p;
}

static void AddDrift(const Scene *scene, Vec3 start, float cycleSeconds, float chance, BOOL treetop, u32 place)
{
    float period = cycleSeconds * (0.85f + 0.3f * Random(place, 1));
    float cycles = scene->time / period + Random(place, 2), cycle = floorf(cycles), age = (cycles - cycle) * period;
    u32 seed = place + (u32)(s32)cycle * 0x9e3779b9u;
    float life = 1.9f + 1.3f * Random(seed, 3);
    if (age >= life || sDriftCount == DRIFT_LIMIT) {
        return;
    }
    float gust = Gust(start.x, start.z, scene->time - age);
    if (Random(seed, 4) >= chance * gust * gust) {
        return;
    }
    if (!treetop) {
        int x = (int)floorf(start.x / 16), z = (int)floorf(start.z / 16);
        if (!IsLooseSnow(scene->field, x, z) || !GroundHeight(scene->field, start.x, start.z, scene->origin.y, &start.y)) {
            return;
        }
    }
    Drift drift = { start, age, life, gust, treetop, seed };
    float ground;
    if (PointVisible(scene->field, DriftPosition(scene, &drift, age, &ground))) {
        sDrifts[sDriftCount++] = drift;
    }
}

static void DrawDriftVeil(const Scene *scene, const Drift *drift, int id)
{
    float u = drift->age / drift->life, ground;
    float fade = scene->strength * Smooth(0, 0.22f, u) * (1 - Smooth(0.5f, 1, u)) * (0.55f + 0.45f * drift->gust);
    Vec3 p = DriftPosition(scene, drift, drift->age, &ground);
    float length = 11 + 15 * Smooth(0, 0.8f, u), height = 2.4f + 4 * u;
    // On white snow the powder shows mostly by the streaks it leaves there.
    if (!drift->treetop && fade > 0.05f) {
        BeginSoft(id, 0.30f * fade, Lit(scene, 14, 18, 27));
        for (int i = 0; i < 4; i++) {
            u32 seed = drift->seed + (u32)i * 0x1b873593u;
            float x = p.x + length * (2.3f * Random(seed, 5) - 0.1f), z = p.z + 13 * ((i + Random(seed, 6)) / 4 - 0.5f);
            float reach = length * (0.35f + 0.35f * Random(seed, 7)), lean = 1.2f * sinf(2.2f * drift->age + TAU * Random(seed, 8));
            WorldQuad(&scene->origin, (Vec3) { x, fminf(ground, p.y) + 0.3f, z }, (Vec3) { reach, 0, lean }, (Vec3) { 0, 0, 1.3f });
        }
        G3_End();
    }
    for (int i = 0; i < 2; i++) {
        float amount = fade * (i ? 0.26f : 0.36f);
        if (amount < 0.02f) {
            continue;
        }
        Vec3 veil = { p.x + (i ? 0.95f : 0.2f) * length, p.y + height * (i ? 1.3f : 0.9f), p.z };
        BeginSoft(id + 1 + i, amount, Lit(scene, 30, 31, 31));
        FacingQuad(scene, veil, length * (i ? 0.8f : 1), height);
        G3_End();
    }
}

static void DrawDriftGrains(const Scene *scene, const Drift *drift)
{
    float ground;
    int count = (drift->treetop ? 12 : scene->snowing ? 16
                                                      : 24)
        + (int)(12 * drift->gust);
    for (int i = 0; i < count; i++) {
        u32 seed = drift->seed + (u32)i * 0x2f0b4c47u;
        // They leave one after another and drop out the same way.
        float age = drift->age - 0.30f * drift->life * Random(seed, 10);
        float life = drift->life * (0.45f + 0.25f * Random(seed, 11)), u = age / life;
        if (u <= 0 || u >= 1) {
            continue;
        }
        Vec3 p = DriftPosition(scene, drift, age, &ground);
        float spread = 0.35f + 0.65f * Smooth(0, 0.6f, u), rise = Random(seed, 12);
        float swirl = TAU * (Random(seed, 13) + age * (0.5f + 0.7f * Random(seed, 14)));
        p.x += 20 * (Random(seed, 15) - 0.3f) * spread + 1.6f * cosf(swirl);
        p.z += 11 * (Random(seed, 16) - 0.5f) * spread;
        p.y += 0.6f + (2 + 11 * rise * rise) * (0.5f + 0.5f * drift->gust) * Smooth(0, 0.7f, u) + 1.4f * spread * (1 + sinf(swirl));
        Grain(scene, p, seed, Random(seed, 17) < 0.6f * drift->gust ? 2 : 1);
    }
}

// ---------------------------------------------------------------------------
// Snow sliding off trees

#define SLIDE_SECONDS 4.4f
#define SLIP          64.0f // Acceleration down the branches.
#define FALL          170.0f

// Avalanche's lump of snow at two sizes.
#define LUMP_TEXTURE 2
#define LUMP_SHAPES  2

static TumbleShape sLumps[LUMP_SHAPES];
static float sLumpShade; // The darkest tone in it.
static int sLumpState; // 0 not loaded, 1 ready, -1 unreadable.

static BOOL LoadLumps(void)
{
    if (sLumpState) {
        return sLumpState > 0;
    }
    sLumpState = -1;
    u32 size = NARC_GetMemberSizeByIndexPair(NARC_INDEX_WAZAEFFECT__EFFECTDATA__WAZA_PARTICLE, avalanche_spa);
    u8 *spa = NARC_AllocAndReadWholeMemberByIndexPair(NARC_INDEX_WAZAEFFECT__EFFECTDATA__WAZA_PARTICLE, avalanche_spa, HEAP_ID_FIELD1);
    if (!spa) {
        return FALSE;
    }
    const u8 *palette;
    u32 colors;
    const u8 *texels = SpaTexture(spa, size, LUMP_TEXTURE, &palette, &colors);
    if (texels) {
        sLumps[0] = (TumbleShape) { .width = 5, .height = 5 };
        sLumps[1] = (TumbleShape) { .width = 4, .height = 4 };
        ShrinkTexture(texels, palette, colors, 4, 2, 5, 0, &sLumps[0]);
        ShrinkTexture(texels, palette, colors, 2, 1, 7, 0, &sLumps[1]);
        sLumpShade = 1;
        for (int i = 0; i < 25; i++) {
            float tone = sLumps[0].tones[i / 5][i % 5];
            sLumpShade = tone > 0 ? fminf(sLumpShade, tone) : sLumpShade;
        }
        sLumpState = 1;
    }
    Heap_Free(spa);
    return sLumpState > 0;
}

typedef struct {
    Vec3 foot; // The middle of the tree on the ground.
    float age, side;
    int lumps;
    u32 seed;
} Slide;

static Slide sSlides[SLIDE_LIMIT];
static int sSlideCount;

typedef struct {
    Vec3 position;
    float age; // Since it hit the ground; negative before.
    BOOL sliding, lands;
} Lump;

// Down the front of a tree, distance measured along it: height above the
// foot, depth from the middle and how far the snow reaches to either side.
static void SlopePoint(float distance, float *y, float *z, float *half)
{
    static const float path[][4] = { { 0, 40.5f, -10, 4 }, { 16, 31, 3.5f, 9 }, { 28.5f, 20, 9.5f, 13 } };
    int i = distance > path[1][0];
    float t = (distance - path[i][0]) / (path[i + 1][0] - path[i][0]);
    *y = path[i][1] + t * (path[i + 1][1] - path[i][1]);
    *z = path[i][2] + t * (path[i + 1][2] - path[i][2]);
    *half = path[i][3] + t * (path[i + 1][3] - path[i][3]);
}

static BOOL PlaceLump(const Scene *scene, const Slide *slide, int index, Lump *lump)
{
    u32 seed = slide->seed + (u32)index * 0x6a09e667u;
    // The lowest snow gives way first and the rest follows it down.
    float order = (index + Random(seed, 1)) / slide->lumps, start = 22 - 17 * order;
    float age = slide->age - 0.55f * order, y, z, half;
    if (age < 0) {
        return FALSE;
    }
    float side = slide->side + 0.95f * (Random(seed, 2) - 0.5f);
    const float edge = 28.5f;
    float slipped = sqrtf(2 * (edge - start) / SLIP);
    lump->sliding = age < slipped;
    SlopePoint(lump->sliding ? start + 0.5f * SLIP * age * age : edge, &y, &z, &half);
    lump->position = (Vec3) { slide->foot.x + side * half, slide->foot.y + y, slide->foot.z + z };
    lump->age = -1;
    lump->lands = FALSE;
    if (lump->sliding) {
        return TRUE;
    }
    float fallen = age - slipped, speed = 0.6f * SLIP * slipped, ground = slide->foot.y;
    float endX = lump->position.x + 2 * side, endZ = lump->position.z + 5;
    lump->lands = LandingHeight(scene->field, endX, endZ, slide->foot.y, &ground);
    float drop = lump->position.y - ground;
    float landing = (sqrtf(speed * speed + 2 * FALL * drop) - speed) / FALL;
    lump->age = fallen - landing;
    float t = fminf(fallen / landing, 1);
    fallen = fminf(fallen, landing);
    lump->position = (Vec3) { lump->position.x + 2 * side * t, lump->position.y - speed * fallen - 0.5f * FALL * fallen * fallen, lump->position.z + 5 * t };
    return TRUE;
}

static void AddSlide(const Scene *scene, Vec3 foot, u32 place)
{
    float period = 26 + 10 * Random(place, 1);
    float cycles = scene->time / period + Random(place, 2), cycle = floorf(cycles), age = (cycles - cycle) * period;
    if (age >= SLIDE_SECONDS || sSlideCount == SLIDE_LIMIT || !PointVisible(scene->field, (Vec3) { foot.x, foot.y + 16, foot.z })) {
        return;
    }
    u32 seed = place + (u32)(s32)cycle * 0x9e3779b9u;
    // Gusts shake it loose.
    float chance = (0.10f + 0.35f * Gust(foot.x, foot.z, scene->time - age)) * (scene->snowing ? 0.7f : 1);
    if (Random(seed, 3) < chance) {
        sSlides[sSlideCount++] = (Slide) { foot, age, 1.3f * (Random(seed, 4) - 0.5f), 10 + (int)(7 * Random(seed, 5)), seed };
    }
}

static void DrawSlideSoft(const Scene *scene, const Slide *slide, int id)
{
    // Powder rolls down behind it, billows off the ground and drifts away.
    for (int i = 0; i < 4; i++) {
        u32 seed = slide->seed + (u32)i * 0x1b873593u;
        float u = (slide->age - 0.75f - 0.16f * i) / (1.5f + 0.7f * Random(seed, 20));
        if (u <= 0 || u >= 1) {
            continue;
        }
        float opacity = scene->strength * (i < 2 ? 0.50f : 0.38f) * Smooth(0, 0.15f, u) * (1 - Smooth(0.3f, 1, u));
        float radius = 5 + 8 * powf(u, 0.6f), side = slide->side + 0.6f * (Random(seed, 21) - 0.5f);
        Vec3 p = { slide->foot.x + side * 13 - 15 * u * u, slide->foot.y, slide->foot.z + 13 };
        p.y += i < 2 ? 16 - 11 * Smooth(0, 0.5f, u) : 3 + 5 * u;
        BeginSoft(id + 1 + i, opacity, Lit(scene, 29, 31, 31));
        FacingQuad(scene, p, radius, radius * 0.7f);
        G3_End();
    }
}

static void DrawLump(const Scene *scene, const Lump *lump, u32 seed)
{
    const TumbleShape *shape = &sLumps[Random(seed, 30) < 0.45f];
    // It tips over as it falls.
    float roll = lump->sliding ? 0 : 0.9f * (Random(seed, 31) - 0.5f), c = cosf(roll), s = sinf(roll);
    const Vec3 *right = &scene->right, *up = &scene->up;
    TumblePose pose = {
        .position = lump->position,
        .across = { c * right->x + s * up->x, c * right->y + s * up->y, c * right->z + s * up->z },
        .along = { s * right->x - c * up->x, s * right->y - c * up->y, s * right->z - c * up->z },
    };
    for (int y = 0; y < shape->height; y++) {
        for (int x = 0; x < shape->width; x++) {
            if (shape->tones[y][x] <= 0) {
                continue;
            }
            // The art's gray becomes the blue of the snow's own shadows.
            float white = fmaxf((shape->tones[y][x] - sLumpShade) / (1.001f - sLumpShade), 0);
            G3_Color(Lit(scene, 24 + 7 * white, 27 + 4 * white, 31));
            DrawTumbleTexel(&pose, shape, &scene->origin, x, y);
        }
    }
}

// The slope it bared, darker and flecked with needles like the edges in the
// tree's own art, until the wind has dusted it over again.
static void DrawBaredSlope(const Scene *scene, const Slide *slide)
{
    for (int row = 5; row < 26; row++) {
        float y, z, half;
        SlopePoint(row + 0.5f, &y, &z, &half);
        for (int column = -5; column <= 5; column++) {
            u32 seed = slide->seed + (u32)(row * 16 + column + 8) * 0x3c6ef372u;
            float edge = fabsf(column) / 5.5f + 0.35f * fabsf(row - 16) / 10;
            // The lowest snow goes first.
            float bared = 0.75f - 0.028f * row + 0.12f * Random(seed, 1), covered = 1.6f + 2.6f * Random(seed, 2) - 1.2f * edge;
            if (slide->age < bared || slide->age > covered || edge > 0.65f + 0.45f * Random(seed, 3) || Random(seed, 4) >= scene->strength) {
                continue;
            }
            if (Random(seed, 5) < 0.12f) {
                G3_Color(Lit(scene, 16, 23, 21));
            } else {
                G3_Color(Lit(scene, 22, 26, 31));
            }
            Vec3 p = { floorf(slide->foot.x + slide->side * half) + column + 0.5f, slide->foot.y + y + 0.4f, slide->foot.z + z + 0.4f };
            FacingQuad(scene, p, 0.5f, 0.5f);
        }
    }
}

static void DrawSlideGrains(const Scene *scene, const Slide *slide)
{
    DrawBaredSlope(scene, slide);
    for (int i = 0; i < slide->lumps; i++) {
        u32 seed = slide->seed + (u32)i * 0x6a09e667u;
        Lump lump;
        if (!PlaceLump(scene, slide, i, &lump) || Random(seed, 33) >= scene->strength) {
            continue;
        }
        if (lump.age < 0) {
            DrawLump(scene, &lump, seed);
            continue;
        }
        // It bursts into crumbs, which lie there until they blend in.
        for (int k = 0; k < 5; k++) {
            u32 crumb = seed + (u32)(k + 1) * 0x3c6ef372u;
            float rest = 0.9f + 1.5f * Random(crumb, 1);
            if (lump.age >= rest || !lump.lands) {
                break;
            }
            float angle = TAU * Random(crumb, 2), t = fminf(lump.age / 0.28f, 1), out = (2 + 7 * Random(crumb, 3)) * (1 - (1 - t) * (1 - t));
            Vec3 p = { lump.position.x + out * cosf(angle), lump.position.y + 0.6f + 14 * Random(crumb, 4) * t * (1 - t), lump.position.z + 0.7f * out * sinf(angle) };
            float half = Random(crumb, 5) < 0.4f && lump.age < 0.6f * rest ? 1 : 0.5f;
            G3_Color(Lit(scene, 23, 26, 31));
            FacingQuad(scene, Offset(scene, p, 0, -0.5f), half, 0.5f);
            G3_Color(Lit(scene, 31, 31, 31));
            FacingQuad(scene, Offset(scene, p, 0, 0.5f), half, 0.5f);
        }
    }
    // Loose grains sift down after it.
    for (int i = 0; i < 46; i++) {
        u32 seed = slide->seed + (u32)i * 0x2f0b4c47u;
        float age = slide->age - 0.35f - 1.1f * Random(seed, 40), y, z, half;
        float life = 0.8f + 1.1f * Random(seed, 41);
        if (age < 0 || age >= life) {
            continue;
        }
        SlopePoint(10 + 18 * Random(seed, 42), &y, &z, &half);
        float side = slide->side + 0.9f * (Random(seed, 43) - 0.5f), sink = 10 + 14 * Random(seed, 44);
        Vec3 p = { slide->foot.x + side * half, slide->foot.y + y - sink * age, slide->foot.z + z + 1 + 4 * fminf(age, 1) };
        if (p.y < slide->foot.y) {
            continue;
        }
        p.x += -5 * age * age + 1.5f * sinf(3 * age + TAU * Random(seed, 45));
        Grain(scene, p, seed, 1);
    }
}

static int FloorDivide(int a, int b)
{
    return a >= 0 ? a / b : -((-a + b - 1) / b);
}

int FieldSnowdrift_Draw(FieldSystem *field, float time, float night, BOOL snowing, float strength)
{
    if (strength <= 0.02f || !LoadLumps()) {
        return 0;
    }
    const MtxFx43 *camera = NNS_G3dGlbGetCameraMtx();
    Scene scene = {
        .field = field,
        .right = { camera->_00 / (float)FX32_ONE, camera->_10 / (float)FX32_ONE, camera->_20 / (float)FX32_ONE },
        .up = { camera->_01 / (float)FX32_ONE, camera->_11 / (float)FX32_ONE, camera->_21 / (float)FX32_ONE },
        .view = { camera->_02 / (float)FX32_ONE, camera->_12 / (float)FX32_ONE, camera->_22 / (float)FX32_ONE },
        .light = AreaLight(field),
        .time = time,
        .night = night,
        .strength = strength,
        .snowing = snowing,
    };
    scene.origin = BeginWorldParticles(field);
    int tileX = (int)floorf(scene.origin.x / 16), tileZ = (int)floorf(scene.origin.z / 16), side = ViewSideTiles(field);
    // Look further upwind: powder from off screen blows into view.
    int left = tileX - side, right = tileX + side + 10, top = tileZ - 14, bottom = tileZ + 11;
    sDriftCount = sSlideCount = sGlintCount = 0;

    for (int chunkZ = FloorDivide(top, CHUNK_TILES); chunkZ <= FloorDivide(bottom, CHUNK_TILES); chunkZ++) {
        for (int chunkX = FloorDivide(left, CHUNK_TILES); chunkX <= FloorDivide(right, CHUNK_TILES); chunkX++) {
            const TreeChunk *chunk = GetTrees(field, chunkX, chunkZ);
            for (int i = 0; chunk && i < chunk->treeCount; i++) {
                const Tree *tree = &chunk->trees[i];
                Vec3 foot = { chunkX * 512 + tree->x, tree->y, chunkZ * 512 + tree->z };
                if (foot.x < left * 16 || foot.x > right * 16 || foot.z < top * 16 || foot.z > (bottom + 2) * 16) {
                    continue;
                }
                u32 place = (u32)(int)foot.x * 0x3c6ef372u ^ (u32)(int)foot.z * 0x510e527fu;
                AddSlide(&scene, foot, place);
                Vec3 crown = { foot.x - 2, foot.y + 38, foot.z - 9 };
                AddDrift(&scene, crown, 9, snowing ? 0.35f : 1.0f, TRUE, place ^ 0x6a09e667u);
            }
        }
    }
    for (int z = top; z <= bottom; z++) {
        for (int x = left; x <= right; x++) {
            u32 place = (u32)x * 0x1b873593u ^ (u32)z * 0x5f356495u;
            Vec3 start = { (x + Random(place, 5)) * 16, 0, (z + Random(place, 6)) * 16 };
            AddDrift(&scene, start, 5, snowing ? 0.15f : 0.8f, FALSE, place);
        }
    }

    // Overlapping layers only blend when their polygon IDs differ.
    for (int i = 0; i < sDriftCount; i++) {
        DrawDriftVeil(&scene, &sDrifts[i], 4 + i % 9 * 3);
    }
    for (int i = 0; i < sSlideCount; i++) {
        DrawSlideSoft(&scene, &sSlides[i], 34 + i % 5 * 5);
    }
    if (sDriftCount + sSlideCount > 0) {
        BeginOpaque(3);
        for (int i = 0; i < sDriftCount; i++) {
            DrawDriftGrains(&scene, &sDrifts[i]);
        }
        for (int i = 0; i < sSlideCount; i++) {
            DrawSlideGrains(&scene, &sSlides[i]);
        }
        G3_End();
        DrawGlints(&scene);
    }
    EndWorldParticles();
    return sDriftCount + sSlideCount;
}
