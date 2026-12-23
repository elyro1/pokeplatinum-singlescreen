#ifndef POKEPLATINUM_FIELD_WORLD_PARTICLES_H
#define POKEPLATINUM_FIELD_WORLD_PARTICLES_H

#include "field_precipitation.h"
#include "map_matrix.h"
#include "map_tile_behavior.h"
#include "player_avatar.h"
#include "terrain_collision_manager.h"

// Shared by particles that live among the scenery.

#define TAU 6.28318531f
// Local vertices are scaled up so the whole view fits G3's fx16 range.
#define VERTEX_SCALE 64

typedef struct {
    float x, y, z;
} Vec3;

static inline float Smooth(float low, float high, float x)
{
    float t = (x - low) / (high - low);
    t = t < 0 ? 0 : (t > 1 ? 1 : t);
    return t * t * (3 - 2 * t);
}

static inline u8 TileBehavior(FieldSystem *field, int x, int z)
{
    // Simple collision maps do not bounds-check their matrix access themselves.
    if (x < 0 || z < 0 || x >= MapMatrix_GetWidth(field->mapMatrix) * 32 || z >= MapMatrix_GetHeight(field->mapMatrix) * 32) {
        return 255;
    }
    return TerrainCollisionManager_GetTileBehavior(field, x, z);
}

static inline BOOL GroundHeight(FieldSystem *field, float x, float z, float hint, float *height)
{
    if (TileBehavior(field, (int)floorf(x / 16), (int)floorf(z / 16)) == 255) {
        return FALSE;
    }
    u8 source;
    fx32 y = TerrainCollisionManager_GetHeight(field, (fx32)(hint * FX32_ONE), (fx32)(x * FX32_ONE), (fx32)(z * FX32_ONE), &source);
    *height = y / (float)FX32_ONE;
    return source != CALCULATED_HEIGHT_SOURCE_NONE;
}

static inline BOOL PointVisible(const FieldSystem *field, Vec3 p)
{
    VecFx32 point = { (fx32)(p.x * FX32_ONE), (fx32)(p.y * FX32_ONE), (fx32)(p.z * FX32_ONE) };
    return FieldVisuals_WaterTileVisible(&point, &field->npcSceneViewMatrix, &field->npcSceneProjectionMatrix);
}

// The light on the land, which carries the time of day: the area's first
// light, as the hardware adds it up. Land models are scaled up, normals
// included, so level ground gets all of its diffuse and specular light.
static inline Vec3 AreaLight(const FieldSystem *field)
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

// Tiles to either side of the player that a view may reach.
static inline int ViewSideTiles(const FieldSystem *field)
{
    return (int)(field->npcSceneViewWidth / 32 * 1.3f) + 2;
}

// Returns the origin that WorldVertex takes: the player's position.
static inline Vec3 BeginWorldParticles(FieldSystem *field)
{
    const VecFx32 *player = PlayerAvatar_GetPos(field->playerAvatar);
    NNS_G3dGeFlushBuffer();
    G3_MtxMode(GX_MTXMODE_POSITION_VECTOR);
    G3_PushMtx();
    G3_LoadMtx43(NNS_G3dGlbGetCameraMtx());
    G3_Translate(player->x, player->y, player->z);
    G3_Scale(VERTEX_SCALE * FX32_ONE, VERTEX_SCALE * FX32_ONE, VERTEX_SCALE * FX32_ONE);
    G3_TexImageParam(GX_TEXFMT_NONE, GX_TEXGEN_NONE, GX_TEXSIZE_S8, GX_TEXSIZE_T8, GX_TEXREPEAT_NONE, GX_TEXFLIP_NONE, GX_TEXPLTTCOLOR0_USE, 0);
    return (Vec3) { player->x / (float)FX32_ONE, player->y / (float)FX32_ONE, player->z / (float)FX32_ONE };
}

static inline void EndWorldParticles(void)
{
    G3_PopMtx(1);
    SIM_SetFieldEffect(0, 0);
}

static inline void WorldVertex(const Vec3 *origin, float x, float y, float z)
{
    const float scale = FX32_ONE / VERTEX_SCALE;
    G3_Vtx((fx16)((x - origin->x) * scale), (fx16)((y - origin->y) * scale), (fx16)((z - origin->z) * scale));
}

// A quad spanning center +/- a +/- b, with an effect's texture coordinates.
static inline void WorldQuad(const Vec3 *origin, Vec3 center, Vec3 a, Vec3 b)
{
    const int signs[4][2] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 } };
    for (int i = 0; i < 4; i++) {
        float s = signs[i][0], t = signs[i][1];
        G3_TexCoord((fx32)((s + 1) * 4 * FX32_ONE), (fx32)((t + 1) * 4 * FX32_ONE));
        WorldVertex(origin, center.x + s * a.x + t * b.x, center.y + s * a.y + t * b.y, center.z + s * a.z + t * b.z);
    }
}

#endif
