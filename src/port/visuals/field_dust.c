#include "port/visuals/field_dust.h"

#include "constants/overworld_weather.h"

#include "field_precipitation.h"

void FieldDust_Begin(const FieldDust *dust, FieldSystem *field, const FieldEnvironment *visible, float night)
{
    G3X_SetFog(FALSE, GX_FOGBLEND_COLOR_ALPHA, GX_FOGSLOPE_0x8000, 0);
    BOOL sand = dust->weather == OVERWORLD_WEATHER_SANDSTORM;
    float amount = dust->intensity;
    float gust = dust->gust;
    FieldGrade grade = visible->grade;
    // Warm light filtered through sand, cool shadows under volcanic smoke.
    grade.shadows[0] *= 1 + amount * (sand ? 0.18f : -0.07f);
    grade.shadows[1] *= 1 - amount * 0.06f;
    grade.shadows[2] *= 1 + amount * (sand ? -0.25f : 0.13f);
    grade.highlights[0] *= 1 + amount * (sand ? 0.13f : 0.08f);
    grade.highlights[1] *= 1 - amount * 0.05f;
    grade.highlights[2] *= 1 - amount * (sand ? 0.28f : 0.11f);
    grade.saturation *= 1 - amount * (sand ? 0.31f : 0.53f);
    grade.exposure *= 1 - amount * (sand ? 0.06f : 0.18f);
    SIM_SetFieldGrade(grade.shadows, grade.highlights, grade.exposure, grade.saturation, grade.contrast);

    float distance = FX_FX32_TO_F32(Camera_GetDistance(field->camera));
    float haze = amount * (sand ? 0.74f + 0.22f * gust : 0.62f + 0.12f * gust);
    const float smoke[] = { 0.78f - 0.50f * night, 0.70f - 0.44f * night, 0.70f - 0.36f * night };
    const float ochre[] = { 1.0f - 0.57f * night, 0.78f - 0.43f * night, 0.46f - 0.15f * night };
    SetPrecipitationHaze(visible, amount, sand ? ochre : smoke, haze,
        distance - 80 + amount * (sand ? 65 - 14 * gust : 67), distance + 120 - amount * (sand ? 63 + 18 * gust : 48));
}

typedef struct {
    float x, y, halfWidth, time;
} DustView;

static void DrawClouds(const FieldDust *dust, const DustView *view, float night)
{
    BOOL sand = dust->weather == OVERWORLD_WEATHER_SANDSTORM;
    GXRgb color = sand ? GX_RGB(31 - (int)(17 * night), 23 - (int)(12 * night), 12 - (int)(4 * night))
                       : GX_RGB(22 - (int)(15 * night), 20 - (int)(13 * night), 21 - (int)(11 * night));
    if (sand) {
        // Backlit sand in the distance gives way to darker banks in the foreground.
        GXRgb shade = GX_RGB(24 - (int)(13 * night), 16 - (int)(8 * night), 8 - (int)(3 * night));
        BeginLayer(dust->intensity, color);
        for (int side = -1; side <= 1; side += 2) {
            float roll = sinf(side * 1.8f + view->time * 2);
            G3_Color(color);
            DrawWindQuad(side * view->halfWidth, 105, 88 + 6 * roll, 52, 0.06f * roll);
            G3_Color(shade);
            DrawWindQuad(side * view->halfWidth, -106, 95 - 6 * roll, 72, 0.09f * roll);
        }
        G3_End();
    }

    BeginLayer(dust->intensity * (sand ? 0.13f + 0.12f * dust->gust : 0.085f), color);
    for (int i = 0; i < (sand ? 56 : 30); i++) {
        float travel = dust->drift * (0.32f + 0.44f * Random(i, 1));
        float x = Wrap(768 * Random(i, 2) - travel - view->x, 768);
        float phase = 6.28f * Random(i, 3) + view->time * (sand ? 1.9f : 0.52f);
        float y = Wrap(380 * Random(i, 4) - view->y - 0.1f * travel + 10 * sinf(phase), 380);
        float width = 60 + 56 * Random(i, 5);
        float height = (28 + 38 * Random(i, 6)) * (sand ? 0.65f : 1);
        if (fabsf(x) > view->halfWidth + width + 15 || fabsf(y) > 96 + height + 24)
            continue;
        DrawWindQuad(x, y, width, height, 0.1f + 0.08f * cosf(phase));
    }
    G3_End();
}

static int DrawAsh(const FieldDust *dust, const DustView *view, float night)
{
    const GXRgb colors[] = {
        GX_RGB(7, 6, 8), GX_RGB(30 - (int)(11 * night), 28 - (int)(10 * night), 26 - (int)(6 * night)),
        GX_RGB(4, 3, 5), GX_RGB(31, 10, 2), GX_RGB(31, 21, 6)
    };
    static const struct {
        int count;
        float depth, radius, opacity;
    } layers[] = {
        { 235, 0.74f, 0.79f, 0.62f },
        { 126, 0.95f, 0.90f, 0.74f },
        { 62, 1.24f, 1.52f, 0.85f },
        { 24, 1.05f, 4.8f, 0.32f },
        { 24, 1.05f, 1.1f, 1.0f },
    };
    int drawn = 0;
    for (int layer = 0; layer < 5; layer++) {
        // Cinders ride the updraft. Glow and core share a trajectory.
        BOOL ember = layer >= 3;
        float depth = layers[layer].depth;
        BeginLayer(dust->intensity * layers[layer].opacity, colors[layer]);
        for (int i = 0; i < layers[layer].count; i++) {
            u32 seed = 500 * (ember ? 4 : layer + 1) + i;
            float wave = 6.28f * Random(seed, 1) + view->time * (1.1f + Random(seed, 2));
            float drift = dust->drift * (0.57f + 0.87f * Random(seed, 3));
            float fall = view->time * (8 + 14 * Random(seed, 4)) * (ember ? -1 : 1);
            float x = Wrap(512 * Random(seed, 5) - depth * (view->x + drift) + 7 * sinf(wave), 512);
            float y = Wrap(224 * Random(seed, 6) - depth * (view->y + fall) + 3 * sinf(1.7f * wave), 224);
            if (fabsf(x) > view->halfWidth + 8 || fabsf(y) > 104)
                continue;
            float radius = layers[layer].radius * (0.75f + 0.5f * Random(seed, 7));
            if (ember) {
                radius *= 0.55f + 0.45f * sinf(wave * 1.8f);
                if (radius < 0.15f)
                    continue;
            }
            float thickness = ember ? radius : radius * (0.31f + 0.56f * fabsf(cosf(wave * 1.5f)));
            DrawWindQuad(x, y, radius, thickness, ember ? 0 : 0.85f * sinf(wave));
            drawn += layer != 3;
        }
        G3_End();
    }
    return drawn;
}

static int DrawSand(const FieldDust *dust, const DustView *view, float night)
{
    GXRgb gold = GX_RGB(31 - (int)(12 * night), 27 - (int)(11 * night), 16 - (int)(5 * night));
    GXRgb grit = GX_RGB(14 - (int)(8 * night), 7 - (int)(4 * night), 3);
    // Sand lifts at the head of each gust and trails off in a thin plume.
    BeginLayer(dust->intensity * (0.09f + 0.12f * dust->gust), gold);
    for (int i = 0; i < 36; i++) {
        float travel = dust->drift * (0.67f + 0.33f * Random(i, 11));
        float x = Wrap(768 * Random(i, 12) - travel - view->x, 768);
        float y = Wrap(310 * Random(i, 13) - travel * 0.1f - view->y, 310);
        if (fabsf(x) > view->halfWidth + 128 || fabsf(y) > 133)
            continue;
        float phase = 6.28f * Random(i, 14) + view->time * 3;
        float height = 4 + 8 * Random(i, 15);
        for (int j = 0; j < 9; j++) {
            float wave = phase + 0.57f * j;
            float offset = j * 13;
            float lift = height * (1 - j * 0.11f);
            DrawWindQuad(x + offset, y + 0.1f * offset + lift * sinf(wave),
                16, lift * 0.73f, 0.1f + 0.044f * lift * cosf(wave));
        }
    }
    G3_End();

    static const struct {
        int count;
        float depth, radius, opacity;
    } layers[] = {
        { 1000, 0.76f, 0.30f, 0.63f },
        { 500, 0.98f, 0.38f, 0.72f },
        { 220, 1.21f, 0.46f, 0.82f },
    };
    int drawn = 0;
    for (int layer = 0; layer < 3; layer++) {
        float depth = layers[layer].depth;
        BeginLayer(dust->intensity * layers[layer].opacity, layer == 1 ? grit : gold);
        for (int i = 0; i < layers[layer].count; i++) {
            u32 seed = 1000 * (layer + 1) + i;
            float speed = depth * (0.68f + 0.75f * Random(seed, 1));
            float travel = dust->drift * speed;
            float x = Wrap(512 * Random(seed, 2) - travel - depth * view->x, 512);
            if (fabsf(x) > view->halfWidth + 12)
                continue;
            float slope = 0.04f + 0.13f * Random(seed, 3);
            float wave = 6.28f * Random(seed, 4) + travel * 0.036f;
            float y = Wrap(224 * Random(seed, 5) - slope * travel - depth * view->y + 4 * sinf(wave), 224);
            float radius = layers[layer].radius * (0.7f + 0.6f * Random(seed, 6));
            float streak = speed * (0.45f + 1.35f * dust->gust) * (0.14f + 0.58f * Random(seed, 7));
            DrawWindQuad(x, y, radius + streak, radius, slope - 0.144f * cosf(wave));
            drawn++;
        }
        G3_End();
    }
    return drawn;
}

int FieldDust_Draw(const FieldDust *dust, FieldSystem *field, float time, float night)
{
    VecFx32 target = Camera_GetTarget(field->camera);
    DustView view = {
        .x = FX_FX32_TO_F32(target.x),
        .y = -FX_FX32_TO_F32(target.z) * 0.86f,
        .halfWidth = field->npcSceneViewWidth * 0.5f,
        .time = time,
    };
    BeginPrecipitation(field);
    DrawClouds(dust, &view, night);
    int count = dust->weather == OVERWORLD_WEATHER_SANDSTORM
        ? DrawSand(dust, &view, night) : DrawAsh(dust, &view, night);
    EndPrecipitation(field);
    return count;
}
