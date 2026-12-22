#include "port/visuals/field_leaves.h"

#include "constants/heap.h"
#include "constants/narc.h"

#include "field_world_particles.h"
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

// Brightness of each texel, 1 for the blade; 0 where there is none.
typedef float LeafShape[LEAF_HEIGHT][LEAF_WIDTH];

static LeafShape sShapes[LEAF_SHAPES];
static int sShapesState; // 0 not loaded, 1 ready, -1 unreadable.

typedef struct {
    Vec3 position, along, across, normal;
    float opacity, height;
} LeafPose;

static u32 Read32(const u8 *data, u32 offset)
{
    return data[offset] | data[offset + 1] << 8 | data[offset + 2] << 16 | (u32)data[offset + 3] << 24;
}

// Shrinks an A3I5 leaf. A texel takes the source tone closest to its block's
// average rather than the average itself, which keeps the outline crisp.
static void ShrinkLeaf(const u8 *texels, const u8 *palette, u32 colors, LeafShape shape)
{
    float brightest = 1;
    for (int y = 0; y < LEAF_HEIGHT; y++) {
        for (int x = 0; x < LEAF_WIDTH; x++) {
            float tones[LEAF_SHRINK * LEAF_SHRINK], sum = 0;
            int covered = 0;
            for (int i = 0; i < LEAF_SHRINK * LEAF_SHRINK; i++) {
                int sourceX = LEAF_LEFT + x * LEAF_SHRINK + i % LEAF_SHRINK;
                int sourceY = LEAF_TOP + y * LEAF_SHRINK + i / LEAF_SHRINK;
                u8 texel = texels[sourceY * 32 + sourceX];
                u32 entry = texel & 31;
                if ((texel >> 5) < 2 || entry >= colors) {
                    continue;
                }
                // The art is all greens, so that channel is its brightness.
                float tone = ((palette[entry * 2] | palette[entry * 2 + 1] << 8) >> 5) & 31;
                tones[covered++] = tone;
                sum += tone;
            }
            shape[y][x] = 0;
            if (covered * 2 < LEAF_SHRINK * LEAF_SHRINK) {
                continue;
            }
            float best = tones[0];
            for (int i = 1; i < covered; i++) {
                if (fabsf(tones[i] - sum / covered) < fabsf(best - sum / covered)) {
                    best = tones[i];
                }
            }
            // The black outline is too harsh at this size.
            shape[y][x] = fmaxf(best, 8);
            brightest = fmaxf(brightest, best);
        }
    }
    for (int y = 0; y < LEAF_HEIGHT; y++) {
        for (int x = 0; x < LEAF_WIDTH; x++) {
            shape[y][x] /= brightest;
        }
    }
}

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
    const u32 texelCount = 32 * 32;
    u32 offset = size >= 0x20 ? Read32(spa, 0x18) : size;
    int loaded = 0;
    for (; loaded < LEAF_SHAPES && offset < size && size - offset >= 32; loaded++) {
        u32 param = Read32(spa, offset + 4);
        u32 palette = Read32(spa, offset + 12), paletteSize = Read32(spa, offset + 16);
        u32 room = size - offset;
        // 32x32, A3I5.
        if ((param & 0xfff) != (GX_TEXFMT_A3I5 | 2 << 4 | 2 << 8) || room < 32 + texelCount
            || palette > room || paletteSize > room - palette) {
            break;
        }
        ShrinkLeaf(spa + offset + 32, spa + offset + palette, paletteSize / 2, sShapes[loaded]);
        offset += Read32(spa, offset + 28);
    }
    Heap_Free(spa);
    if (loaded == LEAF_SHAPES) {
        sShapesState = 1;
    }
    return sShapesState > 0;
}

// Gust fronts roll across the land the way the clouds and the weather drift,
// towards -x, with calmer spells in between.
static float Gust(float x, float z, float time)
{
    float front = sinf(0.021f * x + 0.011f * z + 0.95f * time);
    float spell = sinf(0.0047f * x - 0.006f * z + 0.23f * time + 1.3f);
    return Smooth(-0.1f, 1, front) * (0.62f + 0.38f * spell);
}

// Whether a leaf coming down here would settle on open ground.
static BOOL LandingHeight(FieldSystem *field, float x, float z, float hint, float *height)
{
    int tileX = (int)floorf(x / 16), tileZ = (int)floorf(z / 16);
    return GroundHeight(field, x, z, hint, height) && !TerrainCollisionManager_CheckCollision(field, tileX, tileZ)
        && !TileBehavior_IsSurfable(TileBehavior(field, tileX, tileZ));
}

static void OrientLeaf(LeafPose *pose, float yaw, float pitch, float roll)
{
    float cy = cosf(yaw), sy = sinf(yaw), cp = cosf(pitch), sp = sinf(pitch), cr = cosf(roll), sr = sinf(roll);
    Vec3 up = { -cy * sp, cp, -sy * sp };
    pose->along = (Vec3) { cy * cp, sp, sy * cp };
    pose->across = (Vec3) { -sy * cr + up.x * sr, up.y * sr, cy * cr + up.z * sr };
    pose->normal = (Vec3) { up.x * cr + sy * sr, up.y * cr, up.z * cr - cy * sr };
}

// A leaf's flight depends only on its seed and age, so it holds its course
// as the camera moves. FALSE once it is gone.
static BOOL PoseBlownLeaf(FieldSystem *field, u32 seed, float startX, float startZ, float hint, float age, float gust, LeafPose *pose)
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
    OrientLeaf(pose, yaw, pitch, roll);

    pose->opacity = Smooth(0, 0.18f, age);
    // Over water, trees and ledges it blows away rather than landing.
    pose->opacity *= lands ? 1 - Smooth(flight + REST_SECONDS * 0.4f, flight + REST_SECONDS, age) : 1 - Smooth(0.6f, 0.9f, u);
    return pose->opacity > 0.03f;
}

// A leaf shed by a tree in still air: it swings from side to side on the way
// down, tilting into each swing, and lies on the forest floor for a while.
static BOOL PoseShedLeaf(FieldSystem *field, u32 seed, float startX, float startZ, float hint, float age, LeafPose *pose)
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
    OrientLeaf(pose, yaw, airborne * 0.5f * cosf(swing), roll);
    pose->opacity = Smooth(0, 0.5f, age) * (1 - Smooth(flight + SHED_REST_SECONDS * 0.5f, flight + SHED_REST_SECONDS, age));
    return pose->opacity > 0.03f;
}

static float Dot(Vec3 a, Vec3 b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

// Edge-on, a leaf thins out to a broken line. Hold it a little open to the
// camera; the turn passes too fast to notice.
static void KeepOpen(LeafPose *pose, Vec3 view)
{
    const float least = 0.5f;
    float facing = Dot(pose->normal, view);
    if (fabsf(facing) >= least) {
        return;
    }
    float push = (facing < 0 ? -least : least) - facing;
    Vec3 n = { pose->normal.x + push * view.x, pose->normal.y + push * view.y, pose->normal.z + push * view.z };
    float length = sqrtf(Dot(n, n));
    n = (Vec3) { n.x / length, n.y / length, n.z / length };
    Vec3 along = pose->along;
    float lean = Dot(along, n);
    along = (Vec3) { along.x - lean * n.x, along.y - lean * n.y, along.z - lean * n.z };
    length = sqrtf(Dot(along, along));
    along = (Vec3) { along.x / length, along.y / length, along.z / length };
    pose->normal = n;
    pose->along = along;
    pose->across = (Vec3) { along.y * n.z - along.z * n.y, along.z * n.x - along.x * n.z, along.x * n.y - along.y * n.x };
}

static void DrawShadow(const LeafPose *pose, const Vec3 *origin, float ground, int id)
{
    // Wider and fainter the higher the leaf flies.
    float radius = 2.2f + 0.05f * pose->height;
    SIM_SetFieldEffect(1, pose->opacity * 0.42f / (1 + 0.035f * pose->height));
    G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, id, 30, GX_POLYGON_ATTR_MISC_FOG);
    G3_Color(GX_RGB(0, 3, 2));
    G3_Begin(GX_BEGIN_QUADS);
    WorldQuad(origin, (Vec3) { pose->position.x, ground + 0.2f, pose->position.z }, (Vec3) { radius, 0, 0 }, (Vec3) { 0, 0, radius });
    G3_End();
}

static int Shade(float value)
{
    return value > 31 ? 31 : (int)(value + 0.5f);
}

static void DrawLeaf(const LeafPose *pose, const Vec3 *origin, u32 seed, int id)
{
    // Lighter and yellower than the art, whose green vanishes against the
    // tall grass. The last one has turned gold and is rare.
    static const float colors[][3] = { { 22, 30, 9 }, { 26, 31, 10 }, { 17, 29, 9 }, { 31, 26, 9 } };
    const float *color = colors[(int)(Random(seed, 20) * 3.3f)];
    const float (*shape)[LEAF_WIDTH] = sShapes[Random(seed, 21) < 0.25f];
    // Catches the northwest sun as it turns; the underside is paler.
    float facing = -0.42f * pose->normal.x + 0.80f * pose->normal.y - 0.42f * pose->normal.z;
    float light = 0.92f + 0.22f * fabsf(facing);
    float pale = facing < 0 ? 2.5f : 0;

    SIM_SetFieldEffect(0, 0);
    int alpha = (int)(pose->opacity * 31 + 0.5f);
    G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, id, alpha < 1 ? 1 : alpha, GX_POLYGON_ATTR_MISC_FOG);
    G3_Begin(GX_BEGIN_QUADS);
    for (int y = 0; y < LEAF_HEIGHT; y++) {
        for (int x = 0; x < LEAF_WIDTH; x++) {
            float tone = shape[y][x] * light;
            if (tone <= 0) {
                continue;
            }
            G3_Color(GX_RGB(Shade((color[0] + pale) * tone), Shade(color[1] * tone), Shade((color[2] + pale) * tone)));
            const int corners[4][2] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } };
            for (int i = 0; i < 4; i++) {
                float across = x + corners[i][0] - LEAF_WIDTH * 0.5f, along = y + corners[i][1] - LEAF_HEIGHT * 0.5f;
                WorldVertex(origin, pose->position.x + across * pose->across.x + along * pose->along.x, pose->position.y + across * pose->across.y + along * pose->along.y, pose->position.z + across * pose->across.z + along * pose->along.z);
            }
        }
    }
    G3_End();
}

// Rolls this tile's dice for the current cycle and places its leaf, if any.
static BOOL TileLeaf(FieldSystem *field, int x, int z, float time, float hint, BOOL forest, u32 *seed, LeafPose *pose)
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
            LeafPose pose;
            if (!TileLeaf(field, x, z, time, origin.y, forest, &seed, &pose) || !PointVisible(field, pose.position)) {
                continue;
            }
            KeepOpen(&pose, view);
            int id = 50 + drawn % 13;
            float ground;
            if (GroundHeight(field, pose.position.x, pose.position.z, origin.y, &ground) && ground < pose.position.y) {
                DrawShadow(&pose, &origin, ground, id);
            }
            DrawLeaf(&pose, &origin, seed, id);
            drawn++;
        }
    }
    EndWorldParticles();
    return drawn;
}
