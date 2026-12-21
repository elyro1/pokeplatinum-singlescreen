#ifndef POKEPLATINUM_FIELD_PRECIPITATION_H
#define POKEPLATINUM_FIELD_PRECIPITATION_H

#include <math.h>
#include <nitro.h>
#include <nnsys.h>
#include <simulator/sim.h>

#include "field/field_system.h"
#include "port/visuals/field_visuals.h"

#include "camera.h"

static inline BOOL PrecipitationEnabled(const FieldSystem *field)
{
    return SIM_Config_prj_GetConfig()->weatherEffects
        && !field->encounterEffectBorders && !field->npcSceneNativeViewLocks
        && field->areaLightMan && field->areaLightMan->applyToAreaModelAttrs
        && field->camera && field->camera->projection == CAMERA_PROJECTION_PERSPECTIVE;
}

static inline void SetPrecipitationHaze(const FieldEnvironment *visible, float amount, const float color[3], float haze, float start, float end)
{
    float base = (1 - amount) * visible->hazeStrength;
    float rgb[3];
    for (int c = 0; c < 3; c++) {
        rgb[c] = (base * visible->haze[c] + haze * color[c]) / (base + haze);
    }
    SIM_SetFieldAtmosphere(rgb[0], rgb[1], rgb[2], base + haze, start, end);
}

static inline float Random(u32 seed, u32 property)
{
    u32 value = seed * 0x9e3779b9u ^ property * 0x85ebca6bu;
    value ^= value >> 16;
    value *= 0x7feb352du;
    value ^= value >> 15;
    value *= 0x846ca68bu;
    value ^= value >> 16;
    return (value >> 8) / 16777216.0f;
}

static inline float Wrap(float x, float span)
{
    return x - span * floorf(x / span + 0.5f);
}

// One draw per layer. Radial falloff gives particles a solid core
// and allows overlapping gusts to blend. Coordinates are logical pixels.
static inline void BeginLayer(float opacity, GXRgb color)
{
    SIM_SetFieldEffect(1, opacity);
    G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, 50, 30, GX_POLYGON_ATTR_MISC_NONE);
    G3_Color(color);
    G3_Begin(GX_BEGIN_QUADS);
}

static inline void DrawWindQuad(float x, float y, float length, float radius, float slope)
{
    const int signs[4][2] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 } };
    for (int i = 0; i < 4; i++) {
        float dx = signs[i][0] * length;
        float dy = signs[i][1] * radius;
        G3_TexCoord((signs[i][0] + 1) * 4 * FX32_ONE, (signs[i][1] + 1) * 4 * FX32_ONE);
        G3_Vtx((fx16)((x + dx - slope * dy) * 64), (fx16)((y + dy + slope * dx) * 64), 0);
    }
}

static inline void BeginPrecipitation(FieldSystem *field)
{
    // Draw in front of the tallest trees, below the field UI. Scale local
    // vertices by 64 so a whole wide view fits in G3's signed fx16 range.
    NNS_G3dGeFlushBuffer();
    const float white[] = { 1, 1, 1 };
    SIM_SetFieldGrade(white, white, 1, 1, 1);
    fx32 depth = Camera_GetDistance(field->camera) / 2;
    fx32 scale = FX_Div(depth, field->npcSceneProjectionMatrix._11) * 64 / 96;
    G3_MtxMode(GX_MTXMODE_POSITION_VECTOR);
    G3_PushMtx();
    G3_Identity();
    G3_TexImageParam(GX_TEXFMT_NONE, GX_TEXGEN_NONE, GX_TEXSIZE_S8, GX_TEXSIZE_T8, GX_TEXREPEAT_NONE, GX_TEXFLIP_NONE, GX_TEXPLTTCOLOR0_USE, 0);
    G3_Translate(0, 0, -depth);
    G3_Scale(scale, scale, FX32_ONE);
}

static inline void EndPrecipitation(FieldSystem *field)
{
    G3_PopMtx(1);
    SIM_SetFieldEffect(0, 0);
    FogManager *fog = field->fogMan;
    G3X_SetFog(fog->enabled, fog->mode, fog->slope, fog->offset);
}

#endif
