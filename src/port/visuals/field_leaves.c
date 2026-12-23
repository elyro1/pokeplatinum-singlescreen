#include "port/visuals/field_leaves.h"

#include "constants/heap.h"
#include "constants/narc.h"

#include "field_tumbling.h"
#include "heap.h"
#include "narc.h"

#include "res/graphics/battle/particles/battle_particles.naix"

#define LEAF_LIMIT  96
#define LEAF_SHAPES 2
// The battle art is three times the overworld's scale. This part of its
// 32x32 texture lines the shrunken texels up with the outline and stem.
#define LEAF_SHRINK       3
#define LEAF_LEFT         10
#define LEAF_TOP          2
#define LEAF_WIDTH        4
#define LEAF_HEIGHT       9
#define REST_SECONDS      0.9f
#define SHED_REST_SECONDS 1.8f

static TumbleShape sShapes[LEAF_SHAPES];
static int sShapesState; // 0 not loaded, 1 ready, -1 unreadable.

// The leaves are Razor Leaf's first two textures: a whole leaf and a torn one.
static BOOL LoadShapes(void)
{
    if (sShapesState) {
        return sShapesState > 0;
    }
    sShapesState = -1;
    u32 size = NARC_GetMemberSizeByIndexPair(NARC_INDEX_WAZAEFFECT__EFFECTDATA__WAZA_PARTICLE, razor_leaf_spa);
    u8 *spa = NARC_AllocAndReadWholeMemberByIndexPair(NARC_INDEX_WAZAEFFECT__EFFECTDATA__WAZA_PARTICLE, razor_leaf_spa, HEAP_ID_FIELD1);
    if (!spa) {
        return FALSE;
    }
    int loaded = 0;
    for (; loaded < LEAF_SHAPES; loaded++) {
        const u8 *palette;
        u32 colors;
        const u8 *texels = SpaTexture(spa, size, loaded, &palette, &colors);
        if (!texels) {
            break;
        }
        sShapes[loaded] = (TumbleShape) { .width = LEAF_WIDTH, .height = LEAF_HEIGHT };
        // The black outline is too harsh at this size.
        ShrinkTexture(texels, palette, colors, LEAF_LEFT, LEAF_TOP, LEAF_SHRINK, 8, &sShapes[loaded]);
    }
    Heap_Free(spa);
    if (loaded == LEAF_SHAPES) {
        sShapesState = 1;
    }
    return sShapesState > 0;
}

// A leaf's flight depends only on its seed and age, so it holds its course
// as the camera moves. FALSE once it is gone.
static BOOL PoseBlownLeaf(FieldSystem *field, u32 seed, float startX, float startZ, float hint, float age, float gust, TumblePose *pose)
{
    float flight = 2.5f + 1.7f * Random(seed, 1);
    if (age >= flight + REST_SECONDS) {
        return FALSE;
    }
    float u = fminf(age / flight, 1);
    // Carried off at the gust's speed, then slowing as it comes down.
    float speed = 46 + 34 * gust + 22 * Random(seed, 2);
    float distance = speed * flight * (u - 0.45f * u * u);
    float heading = 0.7f * (Random(seed, 3) - 0.4f);
    float windX = -cosf(heading), windZ = sinf(heading);
    float reach = speed * flight * 0.55f;
    float startY, endY;
    if (!GroundHeight(field, startX, startZ, hint, &startY)) {
        return FALSE;
    }
    float endX = startX + windX * reach, endZ = startZ + windZ * reach;
    BOOL lands = LandingHeight(field, endX, endZ, startY, &endY);
    if (!lands) {
        endY = startY;
    }

    float airborne = Smooth(0, 0.12f, u) * (1 - Smooth(0.78f, 1, u));
    float swing = TAU * (Random(seed, 4) + age / (1.1f + 0.7f * Random(seed, 5)));
    float x = startX + windX * distance + airborne * 3 * sinf(swing);
    float z = startZ + windZ * distance + airborne * 5 * cosf(swing * 0.7f);
    float height = 1 + (15 + 15 * Random(seed, 6) + 12 * gust) * sinf(0.5f * TAU * powf(u, 0.6f)) + airborne * 1.8f * cosf(2 * swing);
    // Some leaves loop once in the eddy behind the gust.
    if (Random(seed, 7) < 0.35f) {
        float start = 0.22f + 0.2f * Random(seed, 8);
        float loop = TAU * Smooth(start, start + 0.32f, u);
        float radius = 5 + 4 * Random(seed, 9);
        x += windX * radius * sinf(loop);
        height += radius * (1 - cosf(loop));
    }
    pose->height = fmaxf(height, 0.4f);
    pose->position = (Vec3) { x, startY + (endY - startY) * Smooth(0.15f, 1, u) + pose->height, z };

    // Tumble about the long axis in half turns, so it ends up lying flat.
    float turns = 3 + floorf(5 * Random(seed, 10));
    float roll = 0.5f * TAU * turns * (1 - powf(1 - u, 1.4f)) * (Random(seed, 11) < 0.5f ? -1 : 1);
    float pitch = airborne * 0.85f * sinf(swing + 1);
    float yaw = TAU * Random(seed, 12) + 2.4f * (Random(seed, 13) - 0.5f) * flight * u + airborne * 0.4f * sinf(swing * 0.6f);
    OrientTumble(pose, yaw, pitch, roll);

    pose->opacity = Smooth(0, 0.18f, age);
    // Over water, trees and ledges it blows away rather than landing.
    pose->opacity *= lands ? 1 - Smooth(flight + REST_SECONDS * 0.4f, flight + REST_SECONDS, age) : 1 - Smooth(0.6f, 0.9f, u);
    return pose->opacity > 0.03f;
}

// A leaf shed by a tree in still air: it swings from side to side on the way
// down, tilting into each swing, and lies on the forest floor for a while.
static BOOL PoseShedLeaf(FieldSystem *field, u32 seed, float startX, float startZ, float hint, float age, TumblePose *pose)
{
    float flight = 4.5f + 2 * Random(seed, 1);
    if (age >= flight + SHED_REST_SECONDS) {
        return FALSE;
    }
    float u = fminf(age / flight, 1);
    float driftX = -10 - 24 * Random(seed, 2), driftZ = -4 + 30 * Random(seed, 3);
    float ground;
    // Under the trees nobody would see it land.
    if (!LandingHeight(field, startX + driftX, startZ + driftZ, hint, &ground)) {
        return FALSE;
    }
    float airborne = Smooth(0, 0.1f, u) * (1 - Smooth(0.86f, 1, u));
    float swing = TAU * (Random(seed, 4) + age / (1.7f + 0.8f * Random(seed, 5)));
    float swingYaw = 0.9f * (Random(seed, 6) - 0.5f);
    float sway = airborne * (5 + 4 * Random(seed, 7)) * sinf(swing);
    // Lowest in the middle of each swing.
    pose->height = fmaxf(0.4f, 0.5f + (36 + 20 * Random(seed, 8)) * (1 - u) - airborne * 1.8f * cosf(2 * swing));
    pose->position = (Vec3) {
        startX + driftX * u + sway * cosf(swingYaw), ground + pose->height, startZ + driftZ * u + sway * sinf(swingYaw)
    };

    float roll = airborne * 0.9f * sinf(swing);
    if (Random(seed, 9) < 0.3f) {
        // A few spin down instead.
        roll = 0.5f * TAU * (4 + floorf(4 * Random(seed, 10))) * u;
    }
    float yaw = TAU * Random(seed, 11) + 1.8f * (Random(seed, 12) - 0.5f) * flight * u;
    OrientTumble(pose, yaw, airborne * 0.5f * cosf(swing), roll);
    pose->opacity = Smooth(0, 0.5f, age) * (1 - Smooth(flight + SHED_REST_SECONDS * 0.5f, flight + SHED_REST_SECONDS, age));
    return pose->opacity > 0.03f;
}

static void DrawLeaf(const TumblePose *pose, const Vec3 *origin, u32 seed, int id)
{
    // Lighter and yellower than the art, whose green vanishes against the
    // tall grass. The last one has turned gold and is rare.
    static const float colors[][3] = { { 22, 30, 9 }, { 26, 31, 10 }, { 17, 29, 9 }, { 31, 26, 9 } };
    const float *color = colors[(int)(Random(seed, 20) * 3.3f)];
    const TumbleShape *shape = &sShapes[Random(seed, 21) < 0.25f];
    // Catches the northwest sun as it turns; the underside is paler.
    float facing = -0.42f * pose->normal.x + 0.80f * pose->normal.y - 0.42f * pose->normal.z;
    float light = 0.92f + 0.22f * fabsf(facing);
    float pale = facing < 0 ? 2.5f : 0;

    BeginTumbleTexels(pose, id);
    for (int y = 0; y < shape->height; y++) {
        for (int x = 0; x < shape->width; x++) {
            float tone = shape->tones[y][x] * light;
            if (tone <= 0) {
                continue;
            }
            G3_Color(GX_RGB(Shade((color[0] + pale) * tone), Shade(color[1] * tone), Shade((color[2] + pale) * tone)));
            DrawTumbleTexel(pose, shape, origin, x, y);
        }
    }
    G3_End();
}

// Rolls this tile's dice for the current cycle and places its leaf, if any.
static BOOL TileLeaf(FieldSystem *field, int x, int z, float time, float hint, BOOL forest, u32 *seed, TumblePose *pose)
{
    u8 behavior = TileBehavior(field, x, z);
    if (behavior == 255) {
        return FALSE;
    }
    BOOL source = forest ? TerrainCollisionManager_CheckCollision(field, x, z) && !TileBehavior_IsSurfable(behavior)
                         : TileBehavior_IsTallGrass(behavior) || TileBehavior_IsVeryTallGrass(behavior);
    if (!source) {
        return FALSE;
    }
    // A cycle outlasts any leaf, so none is cut off by the next.
    u32 tile = (u32)x * 0x1f123bb5u ^ (u32)z * 0x5f356495u;
    float period = (forest ? 8.4f : 5.2f) + 2 * Random(tile, 30);
    float cycles = time / period + Random(tile, 31);
    float cycle = floorf(cycles);
    float age = (cycles - cycle) * period;
    *seed = tile + (u32)cycle * 0x9e3779b9u;
    float startX = (x + 0.15f + 0.7f * Random(*seed, 32)) * 16, startZ = (z + 0.15f + 0.7f * Random(*seed, 33)) * 16;
    if (forest) {
        return Random(*seed, 34) < 0.7f && PoseShedLeaf(field, *seed, startX, startZ, hint, age, pose);
    }
    float gust = Gust(startX, startZ, time - age);
    return Random(*seed, 34) < 0.06f + 0.9f * gust && PoseBlownLeaf(field, *seed, startX, startZ, hint, age, gust, pose);
}

int FieldLeaves_Draw(FieldSystem *field, float time, BOOL forest)
{
    if (!LoadShapes()) {
        return 0;
    }
    Vec3 origin = BeginWorldParticles(field);
    int tileX = (int)floorf(origin.x / 16), tileZ = (int)floorf(origin.z / 16), side = ViewSideTiles(field);
    const MtxFx43 *camera = NNS_G3dGlbGetCameraMtx();
    Vec3 view = { camera->_02 / (float)FX32_ONE, camera->_12 / (float)FX32_ONE, camera->_22 / (float)FX32_ONE };
    int drawn = 0;
    // Look further upwind: leaves from grass off screen blow into view.
    for (int z = tileZ - 14; z <= tileZ + 10; z++) {
        for (int x = tileX - side; x <= tileX + side + 10 && drawn < LEAF_LIMIT; x++) {
            u32 seed;
            TumblePose pose;
            if (!TileLeaf(field, x, z, time, origin.y, forest, &seed, &pose) || !PointVisible(field, pose.position)) {
                continue;
            }
            KeepOpen(&pose, view);
            int id = 50 + drawn % 13;
            float ground;
            if (GroundHeight(field, pose.position.x, pose.position.z, origin.y, &ground) && ground < pose.position.y) {
                DrawTumbleShadow(&pose, &origin, ground, 1, id);
            }
            DrawLeaf(&pose, &origin, seed, id);
            drawn++;
        }
    }
    EndWorldParticles();
    return drawn;
}
