#include "port/visuals/field_fireflies.h"

#include "field_world_particles.h"

#define FIREFLY_LIMIT 80

typedef struct {
    Vec3 position;
    float ground, flash;
} Firefly;

// A quick flash that dies away slowly, then a dark pause.
static float Flash(float phase)
{
    return Smooth(0, 0.10f, phase) * (1 - Smooth(0.20f, 0.62f, phase));
}

static BOOL TileFirefly(FieldSystem *field, int x, int z, float time, float amount, float hint, Firefly *firefly)
{
    u32 seed = (u32)x * 0x2f0b4c47u ^ (u32)z * 0x6c8e9cf5u;
    float chance = Random(seed, 1);
    // Most live in tall grass. They come out one by one at dusk.
    if (chance >= 0.30f * amount) {
        return FALSE;
    }
    u8 behavior = TileBehavior(field, x, z);
    if (behavior == 255 || TileBehavior_IsSurfable(behavior) || TerrainCollisionManager_CheckCollision(field, x, z)) {
        return FALSE;
    }
    BOOL grass = TileBehavior_IsTallGrass(behavior) || TileBehavior_IsVeryTallGrass(behavior);
    if (!grass && chance >= 0.12f * amount) {
        return FALSE;
    }

    float cycles = time / (2.8f + 2.4f * Random(seed, 2)) + Random(seed, 3);
    float phase = cycles - floorf(cycles);
    firefly->flash = Flash(phase);
    if (firefly->flash < 0.03f) {
        return FALSE;
    }
    float homeX = (x + 0.5f) * 16, homeZ = (z + 0.5f) * 16;
    if (!GroundHeight(field, homeX, homeZ, hint, &firefly->ground)) {
        return FALSE;
    }
    float slow = 0.30f + 0.18f * Random(seed, 4), quick = 0.85f + 0.4f * Random(seed, 5);
    float a = TAU * Random(seed, 6), b = TAU * Random(seed, 7), c = TAU * Random(seed, 8);
    firefly->position = (Vec3) {
        homeX + 13 * sinf(slow * time + a) + 4 * sinf(quick * time + b),
        // Each flash rides a short upward swoop.
        firefly->ground + 9 + 5 * sinf(0.7f * slow * time + c) + 1.3f * sinf(1.7f * quick * time + a) + 4 * Smooth(0, 0.6f, phase),
        homeZ + 11 * sinf(0.83f * slow * time + b) + 4 * cosf(quick * time + c),
    };
    return TRUE;
}

static void SetGlow(GXRgb color, float opacity, int id)
{
    SIM_SetFieldEffect(7, opacity);
    G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, id, 30, GX_POLYGON_ATTR_MISC_FOG);
    G3_Color(color);
}

static Vec3 Scale(Vec3 v, float scale)
{
    return (Vec3) { v.x * scale, v.y * scale, v.z * scale };
}

static void DrawFirefly(const Firefly *firefly, const Vec3 *origin, Vec3 right, Vec3 up, BOOL bloom, int id)
{
    const Vec3 *p = &firefly->position;
    float flash = firefly->flash;
    float height = p->y - firefly->ground;

    // Light on the ground, wider and fainter from higher up.
    float radius = 9 + 0.5f * height;
    SetGlow(GX_RGB(20, 31, 7), flash * 0.50f / (1 + 0.05f * height), id);
    G3_Begin(GX_BEGIN_QUADS);
    WorldQuad(origin, (Vec3) { p->x, firefly->ground + 0.5f, p->z }, (Vec3) { radius, 0, 0 }, (Vec3) { 0, 0, radius });
    G3_End();

    // Without bloom the halo has to carry the glow alone.
    radius = (bloom ? 7 : 8) * (0.7f + 0.3f * flash);
    SetGlow(GX_RGB(24, 31, 7), flash * (bloom ? 0.72f : 0.88f), id + 1);
    G3_Begin(GX_BEGIN_QUADS);
    WorldQuad(origin, *p, Scale(right, radius), Scale(up, radius));
    G3_End();

    // The insect: a pixel that grows arms at the height of the flash. This
    // material lights itself, feeds the bloom and mirrors in water.
    SIM_SetFieldEmissiveEffect(10, 1, 1);
    int alpha = (int)(31 * Smooth(0, 0.35f, flash) + 0.5f);
    G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, id + 2, alpha < 1 ? 1 : alpha, GX_POLYGON_ATTR_MISC_FOG);
    G3_Begin(GX_BEGIN_QUADS);
    G3_Color(GX_RGB(31, 31, 20));
    WorldQuad(origin, *p, Scale(right, 0.65f), Scale(up, 0.65f));
    if (flash > 0.45f) {
        G3_Color(GX_RGB(26, 31, 8));
        const float arms[4][2] = { { 1.3f, 0 }, { -1.3f, 0 }, { 0, 1.3f }, { 0, -1.3f } };
        for (int i = 0; i < 4; i++) {
            Vec3 arm = {
                p->x + arms[i][0] * right.x + arms[i][1] * up.x,
                p->y + arms[i][0] * right.y + arms[i][1] * up.y,
                p->z + arms[i][0] * right.z + arms[i][1] * up.z,
            };
            WorldQuad(origin, arm, Scale(right, 0.65f), Scale(up, 0.65f));
        }
    }
    G3_End();
}

int FieldFireflies_Draw(FieldSystem *field, float time, float amount)
{
    if (amount <= 0) {
        return 0;
    }
    Vec3 origin = BeginWorldParticles(field);
    const MtxFx43 *camera = NNS_G3dGlbGetCameraMtx();
    Vec3 right = { camera->_00 / (float)FX32_ONE, camera->_10 / (float)FX32_ONE, camera->_20 / (float)FX32_ONE };
    Vec3 up = { camera->_01 / (float)FX32_ONE, camera->_11 / (float)FX32_ONE, camera->_21 / (float)FX32_ONE };
    BOOL bloom = SIM_Config_prj_GetConfig()->nightGlows && SIM_Config_prj_GetConfig()->emissiveBloom;
    int tileX = (int)floorf(origin.x / 16), tileZ = (int)floorf(origin.z / 16), side = ViewSideTiles(field);
    int drawn = 0;
    for (int z = tileZ - 14; z <= tileZ + 10; z++) {
        for (int x = tileX - side; x <= tileX + side && drawn < FIREFLY_LIMIT; x++) {
            Firefly firefly;
            if (!TileFirefly(field, x, z, time, amount, origin.y, &firefly) || !PointVisible(field, firefly.position)) {
                continue;
            }
            // Each layer needs its own polygon ID to blend over the others.
            // Tiles that share IDs lie too far apart for their glows to meet.
            DrawFirefly(&firefly, &origin, right, up, bloom, 4 + (u32)(x + z * 5) % 19 * 3);
            drawn++;
        }
    }
    EndWorldParticles();
    return drawn;
}
