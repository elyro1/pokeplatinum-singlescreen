#include "port/visuals/field_petals.h"

#include <stdlib.h>
#include <string.h>

#include "constants/heap.h"
#include "constants/narc.h"

#include "port/visuals/field_flowers.h"

#include "field_tumbling.h"
#include "heap.h"
#include "narc.h"

#include "res/graphics/battle/particles/battle_particles.naix"

// Rarely reached: the scan runs north to south, so a limit that is would
// leave the south bare.
#define PETAL_LIMIT  160
#define POLLEN_LIMIT 160
// Petal Dance's petal, seven times the size of the ones on these flowers.
// This part of its 32x32 texture centers the tip and closes the notch, which
// only looks ragged at this size.
#define PETAL_TEXTURE 1
#define PETAL_SHRINK  7
#define PETAL_LEFT    6
#define PETAL_TOP     1
#define PETAL_WIDTH   3
#define PETAL_HEIGHT  4

#define REST_SECONDS 1.4f
#define KICK_LIMIT   10
#define KICK_SECONDS 4.5f

static TumbleShape sPetal;
static int sPetalState; // 0 not loaded, 1 ready, -1 unreadable.

// A tile of flowers the player stepped into.
typedef struct {
    int x, z;
    float time;
    int petals;
} Kick;

static struct {
    Kick kicks[KICK_LIMIT];
    int next;
    int tileX, tileZ;
    float moved, time;
} sSteps;

typedef struct {
    Vec3 start; // On the flower.
    float headingX, headingZ, reach; // Where it comes down, from there.
    float lift, seconds;
} PetalFlight;

static BOOL LoadPetal(void)
{
    if (sPetalState) {
        return sPetalState > 0;
    }
    sPetalState = -1;
    u32 size = NARC_GetMemberSizeByIndexPair(NARC_INDEX_WAZAEFFECT__EFFECTDATA__WAZA_PARTICLE, petal_dance_spa);
    u8 *spa = NARC_AllocAndReadWholeMemberByIndexPair(NARC_INDEX_WAZAEFFECT__EFFECTDATA__WAZA_PARTICLE, petal_dance_spa, HEAP_ID_FIELD1);
    if (!spa) {
        return FALSE;
    }
    const u8 *palette;
    u32 colors;
    const u8 *texels = SpaTexture(spa, size, PETAL_TEXTURE, &palette, &colors);
    if (texels) {
        sPetal = (TumbleShape) { .width = PETAL_WIDTH, .height = PETAL_HEIGHT };
        ShrinkTexture(texels, palette, colors, PETAL_LEFT, PETAL_TOP, PETAL_SHRINK, 1, &sPetal);
        sPetalState = 1;
    }
    Heap_Free(spa);
    return sPetalState > 0;
}

// The flowers whose art covers a point.
static enum FieldFlower FlowerAt(const FieldSystem *field, float x, float z)
{
    return FieldFlowers_AtTile(field, (int)floorf(x / 16), (int)floorf((z - FIELD_FLOWER_SOUTH) / 16));
}

// What a petal comes to rest on: the ground, or the flowers above it.
static BOOL RestingHeight(FieldSystem *field, float x, float z, float hint, float *height)
{
    if (!LandingHeight(field, x, z, hint, height)) {
        return FALSE;
    }
    if (FlowerAt(field, x, z) != FIELD_FLOWER_NONE) {
        *height += FIELD_FLOWER_HEIGHT;
    }
    return TRUE;
}

// Like the leaves', a petal's flight depends only on its seed and age. It is
// lighter: it rises further, sinks slower and sways more.
static BOOL PosePetal(FieldSystem *field, u32 seed, const PetalFlight *flight, float age, TumblePose *pose)
{
    if (age < 0 || age >= flight->seconds + REST_SECONDS) {
        return FALSE;
    }
    float u = age / flight->seconds;
    u = u > 1 ? 1 : u;
    float endX = flight->start.x + flight->headingX * flight->reach, endZ = flight->start.z + flight->headingZ * flight->reach;
    float endY;
    BOOL lands = RestingHeight(field, endX, endZ, flight->start.y - FIELD_FLOWER_HEIGHT, &endY);
    if (!lands) {
        endY = flight->start.y - FIELD_FLOWER_HEIGHT;
    }

    float airborne = Smooth(0, 0.12f, u) * (1 - Smooth(0.82f, 1, u));
    float swing = TAU * (Random(seed, 4) + age / (1.5f + 0.8f * Random(seed, 5)));
    float along = flight->reach * (1.7f * u - 0.7f * u * u);
    float sway = airborne * (4 + 3 * Random(seed, 6)) * sinf(swing);
    float x = flight->start.x + flight->headingX * along - flight->headingZ * sway;
    float z = flight->start.z + flight->headingZ * along + flight->headingX * sway;
    // Up fast, then a long glide that dips in the middle of each swing.
    float height = flight->lift * sinf(0.5f * TAU * powf(u, 0.55f)) - airborne * 1.6f * cosf(2 * swing);
    // Eddies carry some around in a loop or two.
    if (Random(seed, 7) < 0.45f) {
        float start = 0.18f + 0.25f * Random(seed, 8);
        float loop = TAU * (Random(seed, 9) < 0.3f ? 2 : 1) * Smooth(start, start + 0.42f, u);
        float radius = flight->lift * (0.16f + 0.14f * Random(seed, 10));
        x += flight->headingX * radius * sinf(loop);
        z += flight->headingZ * radius * sinf(loop);
        height += radius * (1 - cosf(loop));
    }
    float base = flight->start.y + (endY - flight->start.y) * Smooth(0.1f, 1, u);
    pose->position = (Vec3) { x, fmaxf(base + height, base + 0.4f), z };
    pose->height = pose->position.y - base;

    // It turns over in half turns, so it ends up lying flat.
    float turns = 2 + floorf(flight->seconds * (0.8f + 0.7f * Random(seed, 11)));
    float roll = 0.5f * TAU * turns * (1 - powf(1 - u, 1.3f)) * (Random(seed, 12) < 0.5f ? -1 : 1);
    float yaw = TAU * Random(seed, 13) + 1.6f * (Random(seed, 14) - 0.5f) * flight->seconds * u;
    OrientTumble(pose, yaw, airborne * 0.7f * sinf(swing + 1), roll);

    pose->opacity = Smooth(0, 0.15f, age);
    pose->opacity *= lands ? 1 - Smooth(flight->seconds + REST_SECONDS * 0.4f, flight->seconds + REST_SECONDS, age) : 1 - Smooth(0.7f, 0.95f, u);
    return pose->opacity > 0.03f;
}

static BOOL FlowerTop(FieldSystem *field, int tileX, int tileZ, u32 seed, float hint, Vec3 *top)
{
    top->x = (tileX + 0.15f + 0.7f * Random(seed, 32)) * 16;
    top->z = (tileZ + 0.15f + 0.7f * Random(seed, 33)) * 16 + FIELD_FLOWER_SOUTH;
    if (!GroundHeight(field, top->x, tileZ * 16 + 8, hint, &top->y)) {
        return FALSE;
    }
    top->y += FIELD_FLOWER_HEIGHT;
    return TRUE;
}

static BOOL TilePetal(FieldSystem *field, int x, int z, float time, float amount, float hint, u32 *seed, TumblePose *pose)
{
    // A cycle outlasts any flight, so no petal is cut off by the next.
    u32 tile = (u32)x * 0x3c6ef372u ^ (u32)z * 0x510e527fu;
    float period = 8.6f + 2 * Random(tile, 30);
    float cycles = time / period + Random(tile, 31), cycle = floorf(cycles);
    float age = (cycles - cycle) * period;
    *seed = tile + (u32)(s32)cycle * 0x9e3779b9u;
    float gust = Gust(x * 16, z * 16, time - age);
    if (Random(*seed, 34) >= amount * (0.07f + 0.95f * gust)) {
        return FALSE;
    }
    PetalFlight flight;
    if (!FlowerTop(field, x, z, *seed, hint, &flight.start)) {
        return FALSE;
    }
    float heading = 1.1f * (Random(*seed, 3) - 0.45f);
    flight.headingX = -cosf(heading);
    flight.headingZ = sinf(heading);
    flight.seconds = 4.2f + 2.8f * Random(*seed, 1);
    flight.reach = flight.seconds * (13 + 17 * gust + 8 * Random(*seed, 2));
    flight.lift = 9 + 15 * Random(*seed, 15) + 13 * gust;
    return PosePetal(field, *seed, &flight, age, pose);
}

static void TrackSteps(FieldSystem *field, float time)
{
    int x = PlayerAvatar_GetXPos(field->playerAvatar), z = PlayerAvatar_GetZPos(field->playerAvatar);
    if (time < sSteps.time) {
        // The clock restarts with each map.
        memset(&sSteps, 0, sizeof(sSteps));
        sSteps.tileX = x;
        sSteps.tileZ = z;
    }
    sSteps.time = time;
    int distance = abs(x - sSteps.tileX) + abs(z - sSteps.tileZ);
    if (distance == 0) {
        return;
    }
    sSteps.tileX = x;
    sSteps.tileZ = z;
    BOOL fast = time - sSteps.moved < 0.2f;
    sSteps.moved = time;
    // Anything further is a warp.
    if (distance <= 2 && FieldFlowers_AtTile(field, x, z) != FIELD_FLOWER_NONE) {
        sSteps.kicks[sSteps.next] = (Kick) { x, z, time, fast ? 4 : 2 };
        sSteps.next = (sSteps.next + 1) % KICK_LIMIT;
    }
}

static BOOL KickedPetal(FieldSystem *field, const Kick *kick, int index, float time, float hint, u32 *seed, TumblePose *pose)
{
    *seed = (u32)kick->x * 0x3c6ef372u ^ (u32)kick->z * 0x510e527fu ^ (u32)(kick->time * 64) * 0x9e3779b9u ^ (u32)index * 0x2f0b4c47u;
    PetalFlight flight;
    if (!FlowerTop(field, kick->x, kick->z, *seed, hint, &flight.start)) {
        return FALSE;
    }
    // Scattered to all sides, but leaning downwind.
    float heading = TAU * (index + Random(*seed, 3)) / kick->petals;
    flight.headingX = 0.85f * cosf(heading) - 0.4f;
    flight.headingZ = sinf(heading);
    float length = sqrtf(flight.headingX * flight.headingX + flight.headingZ * flight.headingZ);
    flight.headingX /= length;
    flight.headingZ /= length;
    flight.seconds = 1.7f + (KICK_SECONDS - REST_SECONDS - 1.7f) * Random(*seed, 1);
    flight.reach = 10 + 18 * Random(*seed, 2);
    flight.lift = (kick->petals > 2 ? 12 : 7) + 10 * Random(*seed, 15);
    return PosePetal(field, *seed, &flight, time - kick->time, pose);
}

// The light on the flowers, which carries the time of day: the area's first
// light, as the hardware adds it up. Land models are scaled up, normals
// included, so level ground gets all of its diffuse and specular light.
static Vec3 FlowerLight(const FieldSystem *field)
{
    if (!field->areaLightMan) {
        return (Vec3) { 1, 1, 1 };
    }
    const ModelAttributes *area = field->areaLightMan->areaModelAttrs;
    float light[3];
    for (int c = 0; c < 3; c++) {
        int shift = 5 * c;
        float source = ((area->lightColors[0] >> shift) & 31) / 31.0f;
        float diffuse = ((area->diffuseReflectColor >> shift) & 31) / 31.0f;
        float ambient = ((area->ambientReflectColor >> shift) & 31) / 31.0f;
        float specular = ((area->specularReflectColor >> shift) & 31) / 31.0f;
        float emission = ((area->emissionColor >> shift) & 31) / 31.0f;
        light[c] = fminf(emission + source * (ambient + diffuse + specular), 1);
    }
    return (Vec3) { light[0], light[1], light[2] };
}

static void DrawPetal(const TumblePose *pose, enum FieldFlower flower, Vec3 sky, const Vec3 *origin, u32 seed, int id)
{
    // From the base of the petal to its tip, after the flowers' own colors.
    static const float colors[][2][3] = {
        [FIELD_FLOWER_RED] = { { 29, 13, 14 }, { 31, 25, 25 } },
        [FIELD_FLOWER_BLUE] = { { 11, 19, 29 }, { 22, 28, 31 } },
        [FIELD_FLOWER_PURPLE] = { { 18, 13, 26 }, { 27, 23, 31 } },
        [FIELD_FLOWER_YELLOW] = { { 28, 20, 5 }, { 31, 30, 17 } },
    };
    // Catches the northwest sun as it turns; the underside is paler.
    float facing = -0.42f * pose->normal.x + 0.80f * pose->normal.y - 0.42f * pose->normal.z;
    float light = 0.90f + 0.18f * fabsf(facing) + 0.06f * Random(seed, 20);
    float pale = facing < 0 ? 0.45f : 0;
    const float tint[3] = { sky.x, sky.y, sky.z };

    BeginTumbleTexels(pose, id);
    for (int y = 0; y < sPetal.height; y++) {
        for (int x = 0; x < sPetal.width; x++) {
            float tone = sPetal.tones[y][x];
            if (tone <= 0) {
                continue;
            }
            tone += (1 - tone) * pale;
            int color[3];
            for (int c = 0; c < 3; c++) {
                const float base = colors[flower][0][c], tip = colors[flower][1][c];
                color[c] = Shade((base + (tip - base) * tone) * light * tint[c]);
            }
            G3_Color(GX_RGB(color[0], color[1], color[2]));
            DrawTumbleTexel(pose, &sPetal, origin, x, y);
        }
    }
    G3_End();
}

static BOOL DrawPetalWithShadow(FieldSystem *field, TumblePose *pose, enum FieldFlower flower, Vec3 sky, const Vec3 *origin, Vec3 view, u32 seed, int id)
{
    if (!PointVisible(field, pose->position)) {
        return FALSE;
    }
    KeepOpen(pose, view);
    float surface;
    if (GroundHeight(field, pose->position.x, pose->position.z, origin->y, &surface)) {
        if (FlowerAt(field, pose->position.x, pose->position.z) != FIELD_FLOWER_NONE) {
            surface += FIELD_FLOWER_HEIGHT;
        }
        if (surface < pose->position.y) {
            DrawTumbleShadow(pose, origin, surface, 0.7f, id);
        }
    }
    DrawPetal(pose, flower, sky, origin, seed, id);
    return TRUE;
}

// Pollen drifts up from the flowers and glints as it turns in the light.
static BOOL DrawPollen(FieldSystem *field, int x, int z, float time, float amount, float night, const Vec3 *origin, Vec3 right, Vec3 up)
{
    u32 tile = (u32)x * 0x1b873593u ^ (u32)z * 0x6a09e667u;
    float period = 6 + 4 * Random(tile, 1);
    float cycles = time / period + Random(tile, 2), cycle = floorf(cycles), u = cycles - cycle;
    u32 seed = tile + (u32)(s32)cycle * 0x9e3779b9u;
    if (Random(seed, 3) >= 0.32f * amount) {
        return FALSE;
    }
    Vec3 p;
    if (!FlowerTop(field, x, z, seed, origin->y, &p)) {
        return FALSE;
    }
    float a = TAU * Random(seed, 4), b = TAU * Random(seed, 5);
    p.x += -period * u * (2 + 3 * Random(seed, 6)) + 3 * sinf(0.8f * time + a);
    p.y += 1 + (8 + 16 * Random(seed, 7)) * u + 1.5f * sinf(1.1f * time + b);
    p.z += 3 * sinf(0.6f * time + b);
    float fade = Smooth(0, 0.15f, u) * (1 - Smooth(0.75f, 1, u));
    if (fade < 0.03f || !PointVisible(field, p)) {
        return FALSE;
    }
    float glint = Smooth(0.55f, 1, sinf(time * (1.8f + 1.2f * Random(seed, 8)) + a));
    int id = 4 + (u32)(x + z * 5) % 22 * 2;

    // Gold in the sun, pale under the moon.
    GXRgb haze = night > 0.5f ? GX_RGB(20, 26, 31) : GX_RGB(31, 27, 10);
    GXRgb core = night > 0.5f ? GX_RGB(26, 29, 31) : GX_RGB(31, 30, 17);
    float radius = 2.6f + 2.2f * glint;
    SIM_SetFieldEffect(7, fade * (0.30f + 0.45f * glint));
    G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, id, 30, GX_POLYGON_ATTR_MISC_FOG);
    G3_Color(haze);
    G3_Begin(GX_BEGIN_QUADS);
    WorldQuad(origin, p, (Vec3) { right.x * radius, right.y * radius, right.z * radius }, (Vec3) { up.x * radius, up.y * radius, up.z * radius });
    G3_End();

    SIM_SetFieldEmissiveEffect(10, 1, 0.7f * glint);
    int alpha = (int)(31 * fade * (0.65f + 0.35f * glint) + 0.5f);
    G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, id + 1, alpha < 1 ? 1 : alpha, GX_POLYGON_ATTR_MISC_FOG);
    G3_Color(core);
    G3_Begin(GX_BEGIN_QUADS);
    const float size = 0.5f;
    // The glint grows arms, like a tiny star.
    int count = glint > 0.4f ? 5 : 1;
    static const float arms[5][2] = { { 0, 0 }, { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
    for (int i = 0; i < count; i++) {
        Vec3 arm = {
            p.x + arms[i][0] * right.x + arms[i][1] * up.x,
            p.y + arms[i][0] * right.y + arms[i][1] * up.y,
            p.z + arms[i][0] * right.z + arms[i][1] * up.z,
        };
        WorldQuad(origin, arm, (Vec3) { right.x * size, right.y * size, right.z * size }, (Vec3) { up.x * size, up.y * size, up.z * size });
    }
    G3_End();
    return TRUE;
}

int FieldPetals_Draw(FieldSystem *field, float time, float night)
{
    TrackSteps(field, time);
    if (!LoadPetal()) {
        return 0;
    }
    Vec3 origin = BeginWorldParticles(field);
    const MtxFx43 *camera = NNS_G3dGlbGetCameraMtx();
    Vec3 right = { camera->_00 / (float)FX32_ONE, camera->_10 / (float)FX32_ONE, camera->_20 / (float)FX32_ONE };
    Vec3 up = { camera->_01 / (float)FX32_ONE, camera->_11 / (float)FX32_ONE, camera->_21 / (float)FX32_ONE };
    Vec3 view = { camera->_02 / (float)FX32_ONE, camera->_12 / (float)FX32_ONE, camera->_22 / (float)FX32_ONE };
    int tileX = (int)floorf(origin.x / 16), tileZ = (int)floorf(origin.z / 16), side = ViewSideTiles(field);
    Vec3 sky = FlowerLight(field);
    // Nights are calmer.
    float petals = 1 - 0.65f * night, pollen = 1 - 0.45f * night;
    int drawnPetals = 0, drawnPollen = 0;
    // Look further upwind: petals from flowers off screen blow into view.
    for (int z = tileZ - 14; z <= tileZ + 10; z++) {
        for (int x = tileX - side; x <= tileX + side + 14; x++) {
            enum FieldFlower flower = FieldFlowers_AtTile(field, x, z);
            if (flower == FIELD_FLOWER_NONE) {
                continue;
            }
            u32 seed;
            TumblePose pose;
            if (drawnPollen < POLLEN_LIMIT) {
                drawnPollen += DrawPollen(field, x, z, time, pollen, night, &origin, right, up);
            }
            if (drawnPetals < PETAL_LIMIT && TilePetal(field, x, z, time, petals, origin.y, &seed, &pose)) {
                drawnPetals += DrawPetalWithShadow(field, &pose, flower, sky, &origin, view, seed, 50 + drawnPetals % 13);
            }
        }
    }
    for (int i = 0; i < KICK_LIMIT; i++) {
        const Kick *kick = &sSteps.kicks[i];
        if (kick->petals == 0 || time - kick->time >= KICK_SECONDS) {
            continue;
        }
        enum FieldFlower flower = FieldFlowers_AtTile(field, kick->x, kick->z);
        for (int petal = 0; petal < kick->petals && flower != FIELD_FLOWER_NONE; petal++) {
            u32 seed;
            TumblePose pose;
            if (KickedPetal(field, kick, petal, time, origin.y, &seed, &pose)) {
                drawnPetals += DrawPetalWithShadow(field, &pose, flower, sky, &origin, view, seed, 50 + drawnPetals % 13);
            }
        }
    }
    EndWorldParticles();
    return drawnPetals + drawnPollen;
}
