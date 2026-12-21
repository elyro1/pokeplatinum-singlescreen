#include "port/visuals/field_snow.h"

#include <math.h>
#include <nitro.h>
#include <nnsys.h>
#include <simulator/sim.h>

#include "generated/map_headers.h"

#include "field/field_system.h"
#include "port/visuals/field_visuals.h"

#include "camera.h"

BOOL FieldSnow_Enabled(const FieldSystem *field)
{
    int map = field->location->mapHeaderID;
    return (map == MAP_HEADER_ROUTE_216 || map == MAP_HEADER_ROUTE_217
               || map == MAP_HEADER_ACUITY_LAKEFRONT || map == MAP_HEADER_SNOWPOINT_CITY)
        && SIM_Config_prj_GetConfig()->weatherEffects
        && !field->encounterEffectBorders && !field->npcSceneNativeViewLocks
        && field->areaLightMan && field->areaLightMan->applyToAreaModelAttrs
        && field->camera && field->camera->projection == CAMERA_PROJECTION_PERSPECTIVE;
}

static float Mix(float a, float b, float t)
{
    return a + (b - a) * t;
}

void FieldSnow_Begin(const FieldSnow *snow, FieldSystem *field, float time, float night)
{
    float storm = snow->storm;
    // Keep the path clear in calm weather, then close in from the distance.
    float distance = FX_FX32_TO_F32(Camera_GetDistance(field->camera));
    float gust = FieldSnow_Gust(time - 0.35f);
    G3X_SetFog(FALSE, GX_FOGBLEND_COLOR_ALPHA, GX_FOGSLOPE_0x8000, 0);
    const float shadows[] = { Mix(0.88f, 0.69f, storm), Mix(0.93f, 0.81f, storm), 1.05f };
    const float highlights[] = { Mix(0.90f, 0.79f, storm), Mix(0.95f, 0.90f, storm), 1.04f };
    SIM_SetFieldGrade(shadows, highlights, Mix(0.91f, 0.85f - 0.06f * gust, storm), Mix(1, 0.85f, storm), 1);
    SIM_SetFieldAtmosphere(0.96f - 0.52f * night, 1.0f - 0.51f * night, 1.08f - 0.46f * night,
        Mix(0.50f, 0.85f + 0.12f * gust, storm), distance - 8 - 13 * gust * storm, distance + Mix(84, 55 - 15 * gust, storm));
}

static float Random(u32 seed, u32 property)
{
    u32 value = seed * 0x9e3779b9u ^ property * 0x85ebca6bu;
    value ^= value >> 16;
    value *= 0x7feb352du;
    value ^= value >> 15;
    value *= 0x846ca68bu;
    value ^= value >> 16;
    return (value >> 8) / 16777216.0f;
}

static float Wrap(float x, float span)
{
    return x - span * floorf(x / span + 0.5f);
}

// One draw per layer. Radial falloff gives the flakes a solid core
// and allows overlapping gusts to blend. Coordinates are logical pixels.
static void BeginLayer(float opacity, GXRgb color)
{
    SIM_SetFieldEffect(1, opacity);
    G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, 50, 30, GX_POLYGON_ATTR_MISC_NONE);
    G3_Color(color);
    G3_Begin(GX_BEGIN_QUADS);
}

static void DrawWindQuad(float x, float y, float length, float radius, float slope)
{
    const int signs[4][2] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 } };
    for (int i = 0; i < 4; i++) {
        float dx = signs[i][0] * length;
        float dy = signs[i][1] * radius;
        G3_TexCoord((signs[i][0] + 1) * 4 * FX32_ONE, (signs[i][1] + 1) * 4 * FX32_ONE);
        G3_Vtx((fx16)((x + dx - slope * dy) * 64), (fx16)((y + dy + slope * dx) * 64), 0);
    }
}

typedef struct {
    float time, drift, fall, storm, gust, halfWidth;
    float cameraX, cameraY;
} Wind;

static void DrawPowder(const Wind *wind, float night)
{
    GXRgb ice = GX_RGB(28 - (int)(15 * night), 30 - (int)(13 * night), 31 - (int)(9 * night));
    // Visibility drops away from the player, especially across the wind.
    float edge = Mix(0.13f, 0.46f + 0.33f * wind->gust, wind->storm);
    BeginLayer(edge, ice);
    DrawWindQuad(-230, 0, 208, 235, 0);
    DrawWindQuad(230, 0, 208, 235, 0);
    DrawWindQuad(0, -151, 375, 155, 0.08f);
    DrawWindQuad(0, 150, 380, 140, 0.08f);
    G3_End();

    // The snowfield mesh ends in the lower corners. Let the powder
    // thicken there before the ground runs out, even between gusts.
    BeginLayer(1, ice);
    DrawWindQuad(-wind->halfWidth, -106, 170, 94, 0);
    DrawWindQuad(wind->halfWidth, -106, 170, 94, 0);
    DrawWindQuad(-wind->halfWidth, 110, 108, 61, 0);
    DrawWindQuad(wind->halfWidth, 110, 108, 61, 0);
    G3_End();

    if (wind->storm <= 0)
        return;

    // Broad banks of airborne powder break into finer, faster streamers.
    for (int layer = 0; layer < 2; layer++) {
        BeginLayer(wind->storm * (0.14f + 0.18f * wind->gust) / (layer + 1), ice);
        for (int i = 0; i < 40 * (layer + 1); i++) {
            u32 seed = layer * 100 + i;
            float speed = 88 + 48 * layer + 64 * Random(seed, 1);
            float travel = speed * wind->drift;
            float x = Wrap(720 * Random(seed, 2) - travel - wind->cameraX, 720);
            float wave = 6.28f * Random(seed, 3) + wind->time * 1.6f;
            float y = Wrap(350 * Random(seed, 4) - travel * 0.19f + 9 * sinf(wave) - wind->cameraY, 350);
            float width = 45 + 60 * Random(seed, 5);
            float height = (20 + 27 * Random(seed, 6)) / (layer ? 6 : 1);
            if (fabsf(x) > wind->halfWidth + width + 14 || fabsf(y) > 96 + height + 30)
                continue;
            DrawWindQuad(x, y, width, height, 0.19f - 0.09f * cosf(wave));
        }
        G3_End();
    }

    // Wisps curl back up in the lee of each wave. Short, overlapping
    // segments follow the tangent and taper out at both ends.
    BeginLayer(wind->storm * (0.055f + 0.11f * wind->gust), ice);
    for (int i = 0; i < 36; i++) {
        u32 seed = 300 + i;
        float travel = (170 + 95 * Random(seed, 1)) * wind->drift;
        float x = Wrap(720 * Random(seed, 2) - travel - wind->cameraX, 720);
        float y = Wrap(320 * Random(seed, 3) - travel * 0.19f - wind->cameraY, 320);
        if (fabsf(x) > wind->halfWidth + 80 || fabsf(y) > 120)
            continue;
        float phase = 6.28f * Random(seed, 4) + wind->time * 2.4f;
        float radius = 0.9f + 2.5f * Random(seed, 5);
        for (int j = -5; j <= 5; j++) {
            float wave = phase + 0.45f * j;
            float offset = j * 12;
            DrawWindQuad(x + offset, y + offset * 0.19f + 6 * sinf(wave),
                14, radius * (1 - 0.036f * j * j), 0.19f + 0.225f * cosf(wave));
        }
    }
    G3_End();
}

static int DrawFlakes(const Wind *wind, float night)
{
    static const struct {
        int calmCount, count;
        float speed, fall, radius, opacity;
    } layers[] = {
        { 185, 1050, 105, 13, 0.58f, 0.59f },
        { 96, 415, 195, 21, 0.83f, 0.82f },
        { 28, 95, 310, 31, 1.42f, 0.90f },
    };
    GXRgb white = GX_RGB(31 - (int)(9 * night), 31 - (int)(6 * night), 31 - (int)(3 * night));
    float calm = 1 - wind->storm;
    int drawn = 0;
    for (int layer = 0; layer < 3; layer++) {
        BeginLayer(layers[layer].opacity, white);
        for (int i = 0; i < layers[layer].count; i++) {
            // Extra flakes fade in around the ones already in flight.
            if (i == layers[layer].calmCount) {
                if (wind->storm <= 0)
                    break;
                G3_End();
                BeginLayer(layers[layer].opacity * wind->storm, white);
            }
            u32 seed = 1000 * (layer + 1) + i;
            float speed = layers[layer].speed * (0.7f + 0.6f * Random(seed, 1));
            float travel = wind->drift * speed;
            float parallax = 0.85f + 0.23f * layer;
            float wave = 6.28f * Random(seed, 4) + wind->time * (1 + Random(seed, 5));
            float sway = calm * (4 + 2 * layer) * sinf(wave);
            float x = Wrap(480 * Random(seed, 2) - travel - parallax * wind->cameraX + sway, 480);
            if (fabsf(x) > wind->halfWidth + 10)
                continue;
            float slope = 0.10f + 0.22f * Random(seed, 3);
            float fall = wind->fall * layers[layer].fall * (0.7f + 0.6f * Random(seed, 9));
            float y = Wrap(216 * Random(seed, 6) - slope * travel - fall - parallax * wind->cameraY
                + Mix(1.5f, 5, wind->storm) * sinf(2 * wave), 216);
            float radius = layers[layer].radius * (0.65f + 0.7f * Random(seed, 7));
            float streak = speed * (0.60f + 1.32f * wind->gust) * (0.002f + 0.009f * Random(seed, 8));
            // Broad flakes turn edge-on as they rock from side to side.
            radius *= 1 + calm * (0.45f + 0.18f * sinf(wave));
            float length = radius * (1 - 0.4f * calm * fabsf(cosf(wave))) + wind->storm * streak;
            DrawWindQuad(x, y, length, radius, Mix(0.45f * sinf(wave), slope - 0.12f * cosf(2 * wave), wind->storm));
            drawn++;
        }
        G3_End();
    }
    return drawn;
}

int FieldSnow_Draw(const FieldSnow *snow, FieldSystem *field, float time, float night)
{
    VecFx32 target = Camera_GetTarget(field->camera);
    Wind wind = {
        .time = time,
        .drift = snow->drift,
        .fall = snow->fall,
        .storm = snow->storm,
        .gust = FieldSnow_Gust(time),
        .halfWidth = field->npcSceneViewWidth * 0.5f,
        .cameraX = FX_FX32_TO_F32(target.x),
        .cameraY = -FX_FX32_TO_F32(target.z) * 0.86f,
    };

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
    DrawPowder(&wind, night);
    int count = DrawFlakes(&wind, night);
    G3_PopMtx(1);
    SIM_SetFieldEffect(0, 0);
    FogManager *fog = field->fogMan;
    G3X_SetFog(fog->enabled, fog->mode, fog->slope, fog->offset);
    return count;
}
