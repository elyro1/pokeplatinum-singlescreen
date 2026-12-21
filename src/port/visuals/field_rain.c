#include "port/visuals/field_rain.h"

#include "field_precipitation.h"
#include "map_header.h"
#include "map_matrix.h"
#include "terrain_collision_manager.h"

#define DROP_SPEED_SCALE 1.4f

BOOL FieldRain_Enabled(const FieldSystem *field)
{
    return PrecipitationEnabled(field) && MapHeader_IsOutdoors(field->location->mapHeaderID);
}

void FieldRain_Begin(const FieldRain *rain, FieldSystem *field, const FieldEnvironment *visible, float night)
{
    // Replace the flat grey fog with cool, more distant rain haze.
    G3X_SetFog(FALSE, GX_FOGBLEND_COLOR_ALPHA, GX_FOGSLOPE_0x8000, 0);
    float amount = rain->intensity;
    float storm = rain->storm;
    FieldGrade grade = visible->grade;
    grade.shadows[0] *= 1 - amount * 0.13f;
    grade.shadows[1] *= 1 - amount * 0.05f;
    grade.shadows[2] *= 1 + amount * 0.09f;
    grade.highlights[0] *= 1 - amount * 0.09f;
    grade.highlights[1] *= 1 - amount * 0.04f;
    grade.highlights[2] *= 1 + amount * 0.06f;
    grade.exposure *= 1 - amount * (0.08f + 0.14f * storm);
    SIM_SetFieldGrade(grade.shadows, grade.highlights, grade.exposure, grade.saturation, grade.contrast);

    float distance = FX_FX32_TO_F32(Camera_GetDistance(field->camera));
    float haze = amount * (0.41f + 0.29f * storm);
    float base = (1 - amount) * visible->hazeStrength;
    const float color[] = { 0.59f - 0.39f * night, 0.72f - 0.45f * night, 0.86f - 0.43f * night };
    float rgb[3];
    for (int c = 0; c < 3; c++) {
        rgb[c] = (base * visible->haze[c] + haze * color[c]) / (base + haze);
    }
    SIM_SetFieldAtmosphere(rgb[0], rgb[1], rgb[2], base + haze, distance - 80 + amount * 69, distance + 120 - amount * (35 + 22 * storm));
}

// Narrow tail above a brighter, round leading edge. Local units are
// logical pixels in the air or world units relative to the camera target.
static void Drop(float x, float y, float z, float width, float height, float slope)
{
    for (int i = 0; i < 4; i++) {
        float dy = i < 2 ? -height : height;
        float dx = (i == 0 || i == 3 ? -width : width) * (i < 2 ? 1 : 0.53f);
        G3_TexCoord(i == 0 || i == 3 ? 0 : 8 * FX32_ONE, i < 2 ? 0 : 8 * FX32_ONE);
        G3_Vtx((fx16)((x + dx + dy * slope) * 64), (fx16)((y + dy) * 64), (fx16)(z * 64));
    }
}

// Broad, translucent sheets of spray travel with the wind.
static void DrawSpray(const FieldRain *rain, VecFx32 target, float halfWidth, float night)
{
    GXRgb mist = GX_RGB(19 - (int)(13 * night), 23 - (int)(15 * night), 27 - (int)(14 * night));
    BeginLayer(rain->intensity * (0.036f + 0.09f * rain->storm) * (0.75f + rain->wind), mist);
    for (int i = 0; i < 22; i++) {
        float speed = 66 + 64 * Random(i, 1);
        float x = Wrap(760 * Random(i, 2) - speed * rain->drift - FX_FX32_TO_F32(target.x), 760);
        float y = Wrap(352 * Random(i, 3) - speed * 0.28f * rain->fall + FX_FX32_TO_F32(target.z) * 0.86f, 352);
        float width = 40 + 64 * Random(i, 4);
        float height = 35 + 41 * Random(i, 5);
        if (fabsf(x) > halfWidth + width + height * rain->wind || fabsf(y) > 96 + height) {
            continue;
        }
        Drop(x, y, 0, width, height, rain->wind);
    }
    G3_End();
}

static int DrawRain(const FieldRain *rain, VecFx32 target, float halfWidth, GXRgb color)
{
    static const struct {
        int count, extra;
        float speed, width, length, opacity, parallax;
    } layers[] = {
        { 220, 320, 165, 0.49f, 3.4f, 0.28f, 0.78f },
        { 105, 155, 275, 0.67f, 5.6f, 0.43f, 1.00f },
        { 25, 40, 440, 0.92f, 9.0f, 0.33f, 1.34f },
    };
    float cameraX = FX_FX32_TO_F32(target.x);
    float cameraY = -FX_FX32_TO_F32(target.z) * 0.86f;
    float storm = rain->storm;
    int drawn = 0;
    for (int layer = 0; layer < 3; layer++) {
        float opacity = layers[layer].opacity * rain->intensity;
        BeginLayer(opacity, color);
        for (int i = 0; i < layers[layer].count + layers[layer].extra; i++) {
            if (i == layers[layer].count) {
                if (storm == 0) {
                    break;
                }
                G3_End();
                BeginLayer(opacity * storm, color);
            }
            u32 seed = layer * 1000 + i;
            float speed = DROP_SPEED_SCALE * layers[layer].speed * (0.80f + 0.40f * Random(seed, 1));
            float lean = 0.84f + 0.32f * Random(seed, 2);
            float x = Wrap(480 * Random(seed, 3) - speed * lean * rain->drift - cameraX * layers[layer].parallax, 480);
            if (fabsf(x) > halfWidth + 12) {
                continue;
            }
            float y = Wrap(224 * Random(seed, 4) - speed * rain->fall - cameraY * layers[layer].parallax, 224);
            float length = layers[layer].length * (0.6f + 0.70f * Random(seed, 5)) * (1 + 0.24f * storm);
            Drop(x, y, 0, layers[layer].width, length, lean * rain->wind);
            drawn++;
        }
        G3_End();
    }
    return drawn;
}

static int DrawSplashes(const FieldRain *rain, FieldSystem *field, VecFx32 target, float time, GXRgb color)
{
    // One world-space batch, depth-tested against trees, banks and bridges.
    G3_PushMtx();
    G3_LoadMtx43(NNS_G3dGlbGetCameraMtx());
    G3_Translate(target.x, target.y, target.z);
    G3_Scale(64 * FX32_ONE, 64 * FX32_ONE, 64 * FX32_ONE);
    BeginLayer(rain->intensity * (0.54f + 0.17f * rain->heavy), color);
    int maxX = MapMatrix_GetWidth(field->mapMatrix) * 512 * FX32_ONE;
    int maxZ = MapMatrix_GetHeight(field->mapMatrix) * 512 * FX32_ONE;
    int cx = target.x / (24 * FX32_ONE), cz = target.z / (24 * FX32_ONE);
    int reach = field->npcSceneViewWidth / 48 + 2;
    int drawn = 0;
    for (int z = cz - 6; z <= cz + 6; z++) {
        for (int x = cx - reach; x <= cx + reach; x++) {
            u32 cell = (u32)x * 4639 + z;
            float cycle = time * (0.72f + 0.44f * Random(cell, 1)) + Random(cell, 2);
            float age = cycle - floorf(cycle);
            if (age >= 0.32f) {
                continue;
            }

            u32 seed = cell + (u32)cycle * 37;
            fx32 px = (fx32)((x + Random(seed, 3)) * 24 * FX32_ONE);
            fx32 pz = (fx32)((z + Random(seed, 4)) * 24 * FX32_ONE);
            if (px < 0 || pz < 0 || px >= maxX || pz >= maxZ) {
                continue;
            }
            u8 source;
            fx32 py = TerrainCollisionManager_GetHeight(field, target.y, px, pz, &source);
            if (source == CALCULATED_HEIGHT_SOURCE_NONE) {
                continue;
            }

            float dx = FX_FX32_TO_F32(px - target.x);
            float dy = FX_FX32_TO_F32(py - target.y) + 0.4f;
            float dz = FX_FX32_TO_F32(pz - target.z);
            // The last part of the fall ends at the exact splash point.
            if (age < 0.10f) {
                float height = (0.10f - age) * 410 * DROP_SPEED_SCALE;
                float slope = rain->wind * 0.56f;
                Drop(dx + height * slope, dy + height, dz, 0.62f, fminf(8, height), slope);
                drawn++;
                continue;
            }
            float t = (age - 0.10f) / 0.22f;
            float size = (0.75f + 0.5f * Random(seed, 5)) * (1 - t);
            float rise = t * (1 - t) * (8 + 5 * Random(seed, 6));
            Drop(dx, dy, dz, 1.8f * size, 0.65f * size, 0);
            for (int side = -1; side <= 1; side += 2) {
                float offset = side * (0.4f + 2.4f * t) - rain->wind * t * 2;
                Drop(dx + offset, dy + rise, dz, 0.86f * size, 1.32f * size, side * 0.52f);
            }
            drawn++;
        }
    }
    G3_End();
    G3_PopMtx(1);
    return drawn;
}

int FieldRain_Draw(const FieldRain *rain, FieldSystem *field, float time, float night)
{
    VecFx32 target = Camera_GetTarget(field->camera);
    GXRgb color = GX_RGB(26 - (int)(12 * night), 30 - (int)(12 * night), 31 - (int)(6 * night));
    BeginPrecipitation(field);
    int count = DrawSplashes(rain, field, target, time, color);
    float halfWidth = field->npcSceneViewWidth * 0.5f;
    DrawSpray(rain, target, halfWidth, night);
    count += DrawRain(rain, target, halfWidth, color);
    EndPrecipitation(field);
    return count;
}
