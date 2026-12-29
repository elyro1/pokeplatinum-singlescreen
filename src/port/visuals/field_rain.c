#include "port/visuals/field_rain.h"

#include "port/visuals/field_puddles.h"

#include "field_world_particles.h"

#define DROP_SPEED_SCALE 1.4f
#define STEP_SECONDS     0.9f // How long a footstep's rings spread.
#define SPRAY_SECONDS    0.34f

typedef struct {
    Vec3 position;
    float age, strength;
    BOOL puddle;
} Step;

// The player's footsteps; they only exist while it rains.
static struct {
    Step steps[SIM_RAIN_STEPS];
    int next;
    float time;
    Vec3 last;
} sSteps;
static float sLightning;

void FieldRain_SetLightning(float strength)
{
    sLightning = fminf(fmaxf(strength, 0), 1);
}

static void UpdateSteps(FieldSystem *field, float fill, float time)
{
    float delta = time - sSteps.time;
    sSteps.time = time;
    if (delta < 0 || delta > 0.5f) {
        // Another map, or the first rain in a while.
        for (int i = 0; i < SIM_RAIN_STEPS; i++) {
            sSteps.steps[i].age = STEP_SECONDS;
        }
        delta = 0;
    }
    for (int i = 0; i < SIM_RAIN_STEPS; i++) {
        sSteps.steps[i].age = fminf(sSteps.steps[i].age + delta, STEP_SECONDS);
    }
    const VecFx32 *player = PlayerAvatar_GetPos(field->playerAvatar);
    Vec3 position = { player->x / (float)FX32_ONE, player->y / (float)FX32_ONE, player->z / (float)FX32_ONE };
    float dx = position.x - sSteps.last.x, dz = position.z - sSteps.last.z;
    float distance = dx * dx + dz * dz;
    if (distance < 8 * 8) {
        return;
    }
    sSteps.last = position;
    if (distance > 32 * 32) {
        return; // A warp.
    }
    float depth = FieldPuddles_Depth(position.x, position.z + 4);
    if (depth <= 0) {
        return; // Grass swallows the water.
    }
    BOOL puddle = depth > 1 - fill;
    sSteps.steps[sSteps.next] = (Step) { { position.x, position.y, position.z + 4 }, 0, puddle ? 1 : 0.45f, puddle };
    sSteps.next = (sSteps.next + 1) % SIM_RAIN_STEPS;
}

void FieldRain_Begin(const FieldRain *rain, FieldSystem *field, const FieldEnvironment *visible, float night)
{
    // Replace the flat grey fog with cool, more distant rain haze.
    G3X_SetFog(FALSE, GX_FOGBLEND_COLOR_ALPHA, GX_FOGSLOPE_0x8000, 0);
    float amount = rain->intensity;
    float storm = rain->storm;
    float flash = sLightning * rain->thunder;

    // Under heavy clouds the light is low and blue, and shadows are deep.
    FieldGrade grade = visible->grade;
    grade.shadows[0] *= 1 - amount * (0.20f + 0.06f * storm);
    grade.shadows[1] *= 1 - amount * (0.09f + 0.04f * storm);
    grade.shadows[2] *= 1 + amount * 0.09f;
    grade.highlights[0] *= 1 - amount * (0.13f + 0.05f * storm);
    grade.highlights[1] *= 1 - amount * (0.06f + 0.03f * storm);
    grade.highlights[2] *= 1 + amount * 0.05f;
    grade.exposure *= 1 - amount * (0.19f + 0.12f * storm) * (1 - 0.45f * night);
    grade.saturation *= 1 - amount * (0.10f + 0.06f * storm);
    // Lightning bleaches the land in cold light.
    grade.exposure *= 1 + flash * (0.65f + 0.65f * night);
    grade.saturation *= 1 - 0.45f * flash;
    grade.highlights[2] *= 1 + 0.12f * flash;
    SIM_SetFieldGrade(grade.shadows, grade.highlights, grade.exposure, grade.saturation, grade.contrast);

    float distance = FX_FX32_TO_F32(Camera_GetDistance(field->camera));
    float haze = amount * (0.41f + 0.29f * storm);
    const float color[] = { 0.56f - 0.38f * night, 0.68f - 0.43f * night, 0.82f - 0.41f * night };
    SetPrecipitationHaze(visible, amount, color, haze, distance - 80 + amount * 69, distance + 120 - amount * (35 + 22 * storm));
}

void FieldRain_BeginGround(const FieldRain *rain, FieldSystem *field, float wetness, float time, float night)
{
    float storm = rain->storm;
    float flash = sLightning * rain->thunder;
    // The weather task repeats a flash while it lasts.
    sLightning *= 0.85f;

    FieldPuddles_Update(field);
    SIMRain look = {
        .fill = FieldRain_PuddleFill(rain, wetness),
        .storm = storm,
        .flash = flash,
        // Gusts cross the land faster than any drop falls.
        .drift = { -(rain->fall * 34 + rain->drift * 150), rain->fall * 46 },
        // FieldMap draws sprites four units closer.
        .depth = { -FX_FX32_TO_F32(field->npcSceneProjectionMatrix._22), FX_FX32_TO_F32(field->npcSceneProjectionMatrix._32),
            4 * FX_FX32_TO_F32(field->npcSceneProjectionMatrix._22) },
    };
    static const float day[] = { 0.66f, 0.76f, 0.87f }, dark[] = { 0.25f, 0.38f, 0.54f }, bolt[] = { 0.93f, 0.96f, 1.0f };
    for (int c = 0; c < 3; c++) {
        float sky = day[c] * (1 - 0.18f * storm);
        sky += (dark[c] - sky) * night;
        look.sky[c] = sky + (bolt[c] - sky) * 0.85f * flash;
    }
    UpdateSteps(field, look.fill, time);
    for (int i = 0; i < SIM_RAIN_STEPS; i++) {
        const Step *step = &sSteps.steps[i];
        look.steps[i][0] = step->position.x;
        look.steps[i][1] = step->position.z;
        look.steps[i][2] = step->puddle ? step->age / STEP_SECONDS : 1;
        look.steps[i][3] = step->strength;
    }
    SIM_SetFieldRain(&look);
}

static void BeginDrops(int mode, float opacity, GXRgb color)
{
    SIM_SetFieldEffect(mode, opacity);
    G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, 50, 30, GX_POLYGON_ATTR_MISC_NONE);
    G3_Color(color);
    G3_Begin(GX_BEGIN_QUADS);
}

// Narrow tail above a brighter leading edge. Local units are
// logical pixels in the air or world units relative to the camera target.
static void Drop(float x, float y, float z, float width, float height, float slope)
{
    for (int i = 0; i < 4; i++) {
        float dy = i < 2 ? height : -height;
        float dx = i == 0 || i == 3 ? -width : width;
        G3_TexCoord(i == 0 || i == 3 ? 0 : 8 * FX32_ONE, i < 2 ? 0 : 8 * FX32_ONE);
        G3_Vtx((fx16)((x + dx + dy * slope) * 64), (fx16)((y + dy) * 64), (fx16)(z * 64));
    }
}

// Broad, translucent sheets of spray travel with the wind.
static void DrawSpray(const FieldRain *rain, VecFx32 target, float halfWidth, float night)
{
    GXRgb mist = GX_RGB(19 - (int)(13 * night), 23 - (int)(15 * night), 27 - (int)(14 * night));
    BeginLayer(rain->intensity * (0.045f + 0.10f * rain->storm) * (0.75f + rain->wind), mist);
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

// The rain comes in sheets: how dense it is at a point of the view, 0 to 1.
static float Sheet(const FieldRain *rain, float x, float y)
{
    float across = x - y * 0.45f + rain->fall * 95 + rain->drift * 120;
    float wave = sinf(across * 0.0187f) + 0.6f * sinf(across * 0.0411f + y * 0.012f + 2);
    return 0.62f + 0.24f * wave;
}

static int DrawRain(const FieldRain *rain, VecFx32 target, float halfWidth, GXRgb color)
{
    // From the drizzle far below the camera to drops falling right past it.
    static const struct {
        int count, extra;
        float speed, width, length, opacity, parallax;
    } layers[] = {
        { 430, 330, 170, 0.46f, 4.6f, 0.56f, 0.78f },
        { 240, 220, 290, 0.60f, 8.6f, 0.68f, 1.00f },
        { 62, 70, 480, 0.82f, 15.0f, 0.60f, 1.34f },
        { 7, 11, 800, 2.3f, 34.0f, 0.13f, 1.90f },
    };
    float cameraX = FX_FX32_TO_F32(target.x);
    float cameraY = -FX_FX32_TO_F32(target.z) * 0.86f;
    float storm = rain->storm;
    int drawn = 0;
    for (int layer = 0; layer < 4; layer++) {
        float opacity = layers[layer].opacity * rain->intensity;
        BeginDrops(37, opacity, color);
        for (int i = 0; i < layers[layer].count + layers[layer].extra; i++) {
            if (i == layers[layer].count) {
                if (storm == 0) {
                    break;
                }
                G3_End();
                BeginDrops(37, opacity * storm, color);
            }
            u32 seed = layer * 1000 + i;
            float speed = DROP_SPEED_SCALE * layers[layer].speed * (0.80f + 0.40f * Random(seed, 1));
            float lean = 0.84f + 0.32f * Random(seed, 2);
            float x = Wrap(520 * Random(seed, 3) - speed * lean * rain->drift - cameraX * layers[layer].parallax, 520);
            if (fabsf(x) > halfWidth + 20) {
                continue;
            }
            float y = Wrap(272 * Random(seed, 4) - speed * rain->fall - cameraY * layers[layer].parallax, 272);
            // Drops thin out between the sheets.
            float size = Smooth(0, 0.22f, Sheet(rain, x + cameraX, y + cameraY) - 0.85f * Random(seed, 6));
            if (size <= 0.05f) {
                continue;
            }
            float length = layers[layer].length * (0.65f + 0.70f * Random(seed, 5)) * (1 + 0.30f * storm) * size;
            Drop(x, y, 0, layers[layer].width, length, lean * rain->wind);
            drawn++;
        }
        G3_End();
    }
    return drawn;
}

// One world-space batch, depth-tested against trees, banks and bridges.
static int DrawSplashes(const FieldRain *rain, FieldSystem *field, VecFx32 target, float time, GXRgb color)
{
    enum { DEPTH = 7, LIMIT = 400 };
    static struct {
        float x, y, z, t, size, lift;
    } splashes[LIMIT];
    int splashCount = 0, drawn = 0;
    G3_PushMtx();
    G3_LoadMtx43(NNS_G3dGlbGetCameraMtx());
    G3_Translate(target.x, target.y, target.z);
    G3_Scale(64 * FX32_ONE, 64 * FX32_ONE, 64 * FX32_ONE);
    BeginDrops(37, rain->intensity * (0.70f + 0.15f * rain->heavy), color);
    int maxX = MapMatrix_GetWidth(field->mapMatrix) * 512 * FX32_ONE;
    int maxZ = MapMatrix_GetHeight(field->mapMatrix) * 512 * FX32_ONE;
    int cx = target.x / (24 * FX32_ONE), cz = target.z / (24 * FX32_ONE);
    int reach = field->npcSceneViewWidth / 48 + 2;
    for (int z = cz - DEPTH; z <= cz + DEPTH; z++) {
        for (int x = cx - reach; x <= cx + reach; x++) {
            u32 cell = (u32)x * 4639 + z;
            float cycle = time * (0.85f + 0.44f * Random(cell, 1) + 0.5f * rain->heavy) + Random(cell, 2);
            float age = cycle - floorf(cycle);
            if (age >= 0.40f || splashCount == LIMIT) {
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
            if (age < 0.12f) {
                float height = (0.12f - age) * 410 * DROP_SPEED_SCALE;
                float slope = rain->wind * 0.56f;
                float length = fminf(9, height);
                Drop(dx + (height + length) * slope, dy + height + length, dz, 0.7f, length, slope);
                drawn++;
                continue;
            }
            splashes[splashCount].x = dx;
            splashes[splashCount].y = dy;
            splashes[splashCount].z = dz;
            splashes[splashCount].t = (age - 0.12f) / 0.28f;
            splashes[splashCount].size = 0.9f + 0.6f * Random(seed, 5);
            splashes[splashCount].lift = 10 + 7 * Random(seed, 6);
            splashCount++;
        }
    }
    G3_End();

    BeginDrops(1, rain->intensity * (0.62f + 0.18f * rain->heavy), color);
    for (int i = 0; i < splashCount; i++) {
        float t = splashes[i].t, size = splashes[i].size * (1 - t * t);
        float x = splashes[i].x, y = splashes[i].y, z = splashes[i].z;
        if (t < 0.35f) {
            Drop(x, y + 0.6f, z, 2.2f * size, 0.9f * size, 0);
        }
        // A crown of droplets, thrown up and blown along by the wind.
        for (int side = -1; side <= 1; side++) {
            float offset = side * (0.8f + 4.2f * t) - rain->wind * t * 4;
            float rise = t * (1 - t) * splashes[i].lift * (side == 0 ? 1.5f : 1);
            Drop(x + offset, y + rise, z, 0.80f * size, 1.05f * size, 0);
        }
        drawn++;
    }
    for (int i = 0; i < SIM_RAIN_STEPS; i++) {
        const Step *step = &sSteps.steps[i];
        float t = step->age / SPRAY_SECONDS;
        if (t >= 1) {
            continue;
        }
        float x = step->position.x - FX_FX32_TO_F32(target.x), y = step->position.y - FX_FX32_TO_F32(target.y), z = step->position.z - FX_FX32_TO_F32(target.z);
        int count = step->puddle ? 9 : 4;
        for (int k = 0; k < count; k++) {
            float angle = TAU * (k + 0.6f * Random(k, i + 20)) / count;
            float throw = (step->puddle ? 9 : 5) * (0.6f + 0.6f * Random(k, i + 40));
            float rise = t * (1 - t) * (step->puddle ? 26 : 13) * (0.5f + 0.7f * Random(k, i + 60));
            float size = (step->puddle ? 1.25f : 0.9f) * (1 - t * t);
            Drop(x + cosf(angle) * throw * t, y + 0.6f + rise, z + sinf(angle) * throw * t * 0.7f, size, size * 1.2f, 0);
        }
        drawn++;
    }
    G3_End();
    G3_PopMtx(1);
    return drawn;
}

int FieldRain_Draw(const FieldRain *rain, FieldSystem *field, float time, float night)
{
    // The puddles mirror the scene, but not the drops in front of it.
    SIM_CaptureFieldScene();
    VecFx32 target = Camera_GetTarget(field->camera);
    float light = fminf(1, 1 - night + sLightning * rain->thunder);
    GXRgb color = GX_RGB(15 + (int)(12 * light), 19 + (int)(11 * light), 26 + (int)(5 * light));
    BeginPrecipitation(field);
    int count = DrawSplashes(rain, field, target, time, color);
    float halfWidth = field->npcSceneViewWidth * 0.5f;
    DrawSpray(rain, target, halfWidth, night);
    count += DrawRain(rain, target, halfWidth, color);
    EndPrecipitation(field);
    return count;
}
