#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "res/field/area_data/area_data.naix"
#include "constants/overworld_weather.h"
#include "generated/map_headers.h"
#include "port/arena_scenery.h"
#include "port/visuals/field_lights.h"
#include "port/visuals/field_dust.h"
#include "port/visuals/field_rain.h"
#include "port/visuals/field_snow.h"
#include "port/visuals/field_visuals.h"
#include "overlay005/area_light.h"
#include "port/config/sim_config_prj.h"

#include "lighting_fixtures.h"

// Inspect the painted first-floor windows and room fixtures before upload.
static int uploads, warmWindows;
static BOOL hasFixture, hasPlatform;
static int platformTiles, passageLight;
static BOOL brightShards;

void SIM_SetArenaTexture(int slot, const u8 *pixels, int width, int height)
{
    assert(slot == 2 && height >= 192 && width >= 16 * 64);
    uploads++;
    hasFixture = hasPlatform = brightShards = FALSE;
    for (int y = 128; y < height; y++) {
        for (int x = 0; x < ARENA_CAVE_PLATFORM_TILE * 64; x++) {
            const u8 *pixel = pixels + (y * width + x) * 4;
            if (pixel[3]) {
                hasFixture |= x < 64;
                hasPlatform |= x >= 64 && x < 128;
                brightShards |= pixel[0] > 235 || pixel[1] > 235;
            }
        }
    }
    warmWindows = 0;
    // Sample one pane in each 32-pixel storefront.
    for (int x = 4; x < width; x += 32) {
        const u8 *rgb = pixels + (10 * width + x) * 4;
        if (rgb[0] > 245 && rgb[1] > 175 && rgb[2] < 160) {
            warmWindows++;
        }
    }
    // The light on the ground must lead to the opening in the panorama.
    int entrance = lroundf((ArenaScenery_CaveBearing() / 6.2831853f - 0.25f) * width);
    passageLight = pixels[(12 * width + entrance) * 4];
    // The four cutouts meet at the centre, with transparent outer corners.
    platformTiles = 0;
    for (int i = 0; i < 4; i++) {
        int x = (i & 1) ? 0 : 63, y = (i & 2) ? 0 : 63;
        const u8 *alpha = pixels + (128 * width + (ARENA_CAVE_PLATFORM_TILE + i) * 64) * 4 + 3;
        if (alpha[(y * width + x) * 4] && !alpha[((63 - y) * width + 63 - x) * 4]) {
            platformTiles++;
        }
    }
}

static void CheckArenaLighting(void)
{
    SIM_Config_prj_type *settings = SIM_Config_prj_GetConfig();
    SIM_Config_prj_LoadDefaults(settings);
    ArenaLight noon = ArenaScenery_Light(12 * 3600, 0);
    ArenaLight gold = ArenaScenery_Light(18 * 3600, 0);
    ArenaLight night = ArenaScenery_Light(0, 0);
    ArenaLight unlit = ArenaScenery_Light(-1, 0);
    assert(noon.sunset == 0 && noon.night == 0 && noon.lamps == 0 && noon.fireflies == 0);
    assert(ArenaScenery_Light(8 * 3600, 0).shadowSide < 0 && noon.shadowSide == 0 && gold.shadowSide > 0);
    assert(night.shadowSide == 0 && unlit.shadowSide == 0 && night.shadowStrength < noon.shadowStrength);
    assert(gold.sunset == 1 && gold.shadowReach > 2 * noon.shadowReach);
    ArenaLight overcast = ArenaScenery_Light(18 * 3600, 6);
    assert(overcast.sunset < gold.sunset);

    // Both kinds of sky put the sun at the same bearing. The desert paints its own.
    ArenaSun meadow = ArenaScenery_Sun(0, gold.sunset);
    assert(meadow.opacity == 1 && meadow.x < 0 && meadow.z < 0);
    const int outdoor[] = { 0, 1, 2, 3, 6, 7, 8, 10, 16 };
    for (int i = 0; i < NELEMS(outdoor); i++) {
        ArenaSun sun = ArenaScenery_Sun(outdoor[i], gold.sunset);
        assert(sun.opacity == 1 && fabsf(sun.x / sun.z - meadow.x / meadow.z) < 0.001f);
        assert(ArenaScenery_Sun(outdoor[i], noon.sunset).opacity == 0);
        assert(ArenaScenery_Sun(outdoor[i], overcast.sunset).opacity == 0);
    }
    assert(ArenaScenery_Sun(4, gold.sunset).opacity == 0);
    ArenaSun desert = ArenaScenery_Sun(9, gold.sunset);
    assert(desert.opacity == 1 && desert.x < ArenaScenery_Sun(10, gold.sunset).x);

    assert(night.night == 1 && night.fireflies == 1 && night.lamps == 1);
    assert(night.shadowReach < noon.shadowReach && unlit.shadowReach == night.shadowReach);
    assert(unlit.night == 0 && unlit.lamps == 0 && unlit.fireflies == 0);
    ArenaLight previous = noon;
    for (int t = 16 * 3600; t <= 20 * 3600; t += 60) {
        ArenaLight light = ArenaScenery_Light(t, 0);
        assert(light.lamps >= previous.lamps && light.fireflies >= previous.fireflies);
        previous = light;
    }

    for (int town = 2; town <= 3; town++) {
        assert(ArenaScenery_Load(town, noon) == town);
        int dayWindows = warmWindows;
        int before = uploads;
        assert(ArenaScenery_Load(town, night) == town);
        assert(dayWindows == 0 && warmWindows > 50 && warmWindows < 96);
        assert(uploads == before + 1);
        assert(ArenaScenery_Load(town, night) == town && uploads == before + 1);
        assert(ArenaScenery_Load(town, noon) == town && warmWindows == dayWindows);
    }
    assert(ArenaScenery_Load(4, unlit) == 4 && platformTiles == 4 && !brightShards);
    int daylight = passageLight;
    assert(ArenaScenery_Load(5, unlit) == 5 && platformTiles == 4 && !brightShards);
    assert(daylight > passageLight);
    assert(ArenaScenery_Load(37, unlit) == 37 && brightShards);
    puts("PASS: cave entrances, stone platforms and separate ice cave");

    // The Distortion World and Cynthia use the same BW2 model. Switching
    // between them must replace the atlas, but a second frame reuses it.
    assert(ArenaScenery_Load(18, unlit) == 18 && !hasFixture && !hasPlatform);
    int before = uploads;
    assert(ArenaScenery_Load(ARENA_SCENE_CHAMPION_ROOM, unlit) == ARENA_SCENE_CHAMPION_ROOM);
    assert(hasFixture && hasPlatform);
    assert(ArenaScenery_Load(ARENA_SCENE_CHAMPION_ROOM, unlit) == ARENA_SCENE_CHAMPION_ROOM && uploads == before + 1);
    assert(ArenaScenery_Load(18, unlit) == 18 && !hasFixture && !hasPlatform && uploads == before + 2);
    settings->enhancedDayNight = settings->nightGlows = FALSE;
    ArenaLight disabled = ArenaScenery_Light(0, 0);
    assert(disabled.lamps == 0 && disabled.night == 0 && disabled.fireflies == 1);
    assert(ArenaScenery_Light(18 * 3600, 0).sunset == 0);
    SIM_Config_prj_LoadDefaults(settings);
    puts("PASS: arena twilight, shadow length, town window lighting and atlas reuse");
}

static int Channel(GXRgb color, int shift)
{
    return (color >> shift) & 31;
}

static void CameraPoint(const VecFx32 *position, const MtxFx43 *view, double result[3])
{
    const fx32 values[3] = { position->x, position->y, position->z };
    for (int axis = 0; axis < 3; axis++) {
        result[axis] = view->m[3][axis] / (double)FX32_ONE;
        for (int j = 0; j < 3; j++) result[axis] += values[j] / (double)FX32_ONE * view->m[j][axis] / FX32_ONE;
    }
}
static void CheckHaloAlignment(void)
{
    const VecFx32 window = { 5089 * FX32_ONE, 146 * FX32_ONE, 8352 * FX32_ONE };
    // Quantized tilted camera, moving the source across the full viewport.
    MtxFx43 view = {0};
    view._00 = FX32_ONE; view._11 = view._22 = 2107;
    view._12 = 3512; view._21 = -3512;
    for (int x = -400; x <= 400; x += 80) {
        for (int y = -200; y <= 200; y += 80) {
            view._30 = (x - 5089) * FX32_ONE;
            view._31 = y * FX32_ONE - (fx32)(146 * view._11 + 8352 * view._21);
            view._32 = -650 * FX32_ONE - (fx32)(146 * view._12 + 8352 * view._22);
            double source[3], moved[3];
            CameraPoint(&window, &view, source);
            for (int offset = 7; offset <= 79; offset += 24) {
                VecFx32 halo;
                float scale = FieldVisuals_PositionHalo(&window, &view, offset, TRUE, &halo);
                CameraPoint(&halo, &view, moved);
                assert(moved[2] > source[2]);
                assert(fabs(source[0] / source[2] - moved[0] / moved[2]) < 2e-6);
                assert(fabs(source[1] / source[2] - moved[1] / moved[2]) < 2e-6);
                assert(fabs(scale / moved[2] - 1 / source[2]) < 2e-8);
                scale = FieldVisuals_PositionHalo(&window, &view, offset, FALSE, &halo);
                CameraPoint(&halo, &view, moved);
                assert(scale == 1 && moved[2] > source[2]);
                assert(fabs(moved[0] - source[0]) < 0.001);
                assert(fabs(moved[1] - source[1]) < 0.001);
            }
        }
    }
    puts("PASS: halo center and apparent size stay aligned across moving perspective/orthographic views");
}

static void CheckRouteDust(int fps)
{
    float delta = 1.0f / fps;
    int frames = 3 * fps / 2;
    const int weather[] = { OVERWORLD_WEATHER_SLOW_ASHFALL, OVERWORLD_WEATHER_SANDSTORM };
    for (int w = 0; w < 2; w++) {
        FieldDust dust = { 0 };
        FieldDust_Update(&dust, FALSE, OVERWORLD_WEATHER_CLEAR, 0, delta);
        for (int i = 1; i <= frames; i++) {
            FieldDust prev = dust;
            FieldDust_Update(&dust, TRUE, weather[w], i * delta, delta);
            assert(dust.weather == weather[w] && dust.gust >= 0 && dust.gust <= 1);
            assert(dust.intensity >= prev.intensity && dust.intensity - prev.intensity <= delta + 1e-5f);
            float speed = (dust.drift - prev.drift) * fps;
            if (weather[w] == OVERWORLD_WEATHER_SANDSTORM)
                assert(speed >= 119.99f && speed <= 305.01f);
            else
                assert(speed >= 3.99f && speed <= 20.01f);
        }
        assert(fabsf(dust.intensity - 1) < 1e-5f);

        for (int i = 1; i <= fps / 2; i++) {
            FieldDust prev = dust;
            FieldDust_Update(&dust, TRUE, OVERWORLD_WEATHER_CLEAR, 1.5f + i * delta, delta);
            assert(dust.weather == weather[w] && dust.drift > prev.drift);
            assert(dust.intensity < prev.intensity && prev.intensity - dust.intensity <= delta + 1e-5f);
        }
        FieldDust prev = dust;
        FieldDust_Update(&dust, TRUE, weather[w], 2 + delta, delta);
        assert(dust.drift > prev.drift && dust.intensity > prev.intensity && dust.intensity < 1);
        for (int i = 1; i <= frames; i++)
            FieldDust_Update(&dust, TRUE, OVERWORLD_WEATHER_CLEAR, 2 + (i + 1) * delta, delta);
        assert(dust.intensity == 0 && dust.drift == 0);

        FieldDust_Update(&dust, FALSE, weather[w], 0, delta);
        assert(dust.intensity == 1 && dust.drift > 0);
        FieldDust_Update(&dust, FALSE, OVERWORLD_WEATHER_CLEAR, delta, delta);
        assert(dust.intensity == 0 && dust.drift == 0);
    }
}

static void CheckRouteRain(int fps)
{
    FieldRain rain = { 0 };
    float delta = 1.0f / fps;
    int frames = 3 * fps / 2;
    FieldRain_Update(&rain, FALSE, OVERWORLD_WEATHER_CLEAR, 0, delta);
    assert(rain.intensity == 0 && rain.storm == 0);

    for (int i = 1; i <= frames; i++) {
        FieldRain prev = rain;
        FieldRain_Update(&rain, TRUE, OVERWORLD_WEATHER_RAINING, i * delta, delta);
        assert(rain.intensity >= prev.intensity && rain.intensity - prev.intensity <= delta + 1e-5f);
        assert(rain.storm == 0 && rain.fall > prev.fall && rain.drift > prev.drift);
        assert(fabsf(rain.drift - prev.drift - rain.wind * delta) < 1e-5f);
    }
    assert(fabsf(rain.intensity - 1) < 1e-5f);

    for (int weather = OVERWORLD_WEATHER_HEAVY_RAIN; weather <= OVERWORLD_WEATHER_THUNDERSTORM; weather++) {
        float before = rain.storm;
        for (int i = 1; i <= frames; i++) {
            FieldRain prev = rain;
            FieldRain_Update(&rain, TRUE, weather, i * delta, delta);
            assert(rain.intensity == 1 && rain.storm >= prev.storm && rain.storm - prev.storm <= delta);
            assert(rain.fall > prev.fall && rain.fall - prev.fall <= 1.23f * delta);
            assert(fabsf(rain.drift - prev.drift - rain.wind * (rain.fall - prev.fall)) < 1e-5f);
        }
        assert(rain.storm > before);
    }
    assert(fabsf(rain.storm - 1) < 1e-5f);

    // Turn back before the rain clears, then leave the field entirely.
    for (int i = 0; i < fps / 2; i++) {
        FieldRain_Update(&rain, TRUE, OVERWORLD_WEATHER_CLOUDY, i * delta, delta);
    }
    FieldRain prev = rain;
    FieldRain_Update(&rain, TRUE, OVERWORLD_WEATHER_RAINING, 0.5f, delta);
    assert(rain.intensity > prev.intensity && rain.intensity - prev.intensity <= delta);
    assert(rain.storm < prev.storm && rain.drift > prev.drift);
    FieldRain_Update(&rain, FALSE, OVERWORLD_WEATHER_CLEAR, 0, delta);
    assert(rain.intensity == 0 && rain.storm == 0 && rain.drift == 0 && rain.fall == 0);
    FieldRain_Update(&rain, FALSE, OVERWORLD_WEATHER_THUNDERSTORM, 0, delta);
    assert(rain.intensity == 1 && rain.storm == 1);
    for (int i = 1; i <= frames; i++) {
        float previous = rain.intensity;
        FieldRain_Update(&rain, TRUE, OVERWORLD_WEATHER_CLEAR, i * delta, delta);
        assert(rain.intensity <= previous && previous - rain.intensity <= delta + 1e-5f);
    }
    assert(rain.intensity < 1e-5f && rain.storm < 1e-5f);
}

static void CheckRouteSnow(int fps)
{
    FieldSnow snow = { 0 };
    float delta = 1.0f / fps;
    FieldSnow_Update(&snow, FALSE, FALSE, 0, delta);
    assert(snow.storm == 0);

    // Cross both ways without resetting the flakes' travel.
    int frames = 3 * fps / 2;
    for (int i = 1; i <= 2 * frames; i++) {
        FieldSnow prev = snow;
        BOOL entering = i <= frames;
        FieldSnow_Update(&snow, TRUE, entering, i * delta, delta);
        float change = entering ? snow.storm - prev.storm : prev.storm - snow.storm;
        assert(change >= 0 && change <= delta + 1e-5f);
        assert(snow.drift > prev.drift && snow.drift - prev.drift < 2 * delta);
        assert(snow.fall >= prev.fall && snow.fall - prev.fall <= delta + 1e-5f);
        if (i == frames)
            assert(fabsf(snow.storm - 1) < 1e-5f);
    }
    assert(snow.storm < 1e-5f);

    // Double back during a gust, then load directly into a blizzard.
    for (int i = 0; i < fps / 2; i++)
        FieldSnow_Update(&snow, TRUE, TRUE, i * delta, delta);
    float before = snow.storm;
    FieldSnow_Update(&snow, TRUE, FALSE, 0.5f, delta);
    assert(snow.storm < before && snow.storm > before - delta && snow.storm > 0);
    float low = 2, high = 0;
    for (int i = 0; i < 120 * fps; i++) {
        float drift = i ? snow.drift : 0;
        FieldSnow_Update(&snow, i != 0, TRUE, i * delta, delta);
        assert(snow.storm == 1 && snow.fall == 0);
        float speed = (snow.drift - drift) * fps;
        low = fminf(low, speed);
        high = fmaxf(high, speed);
    }
    assert(fabsf(low - 0.41f * 1.50f) < 0.002f);
    assert(fabsf(high - 1.59f * 1.20f) < 0.002f);
}

static void CheckRouteLighting(int fps)
{
    FieldEnvironment clear = { 0 }, rain = { 0 };
    const int noon = 12 * 3600;
    FieldVisuals_IdentityGrade(&clear.grade);
    FieldVisuals_Atmosphere(FIELD_ATMOSPHERE_PLAIN, OVERWORLD_WEATHER_CLEAR, noon, TRUE, clear.haze, &clear.hazeStrength);
    clear.mist = (FieldMist) { { 0.09f, 0.13f, 0.23f }, 0.12f, 32, TRUE };
    FieldVisuals_Grade(noon, FIELD_ATMOSPHERE_PLAIN, OVERWORLD_WEATHER_RAINING, &rain.grade);
    FieldVisuals_Atmosphere(FIELD_ATMOSPHERE_PLAIN, OVERWORLD_WEATHER_RAINING, noon, TRUE, rain.haze, &rain.hazeStrength);
    FieldVisuals_GroundMist(FIELD_ATMOSPHERE_PLAIN, OVERWORLD_WEATHER_RAINING, noon,
        rain.mist.color, &rain.mist.strength, &rain.mist.depth);

    FieldEnvironmentTransition state = { 0 };
    float delta = 1.0f / fps;
    FieldVisuals_UpdateEnvironment(&state, &clear, FALSE, TRUE, delta);
    for (int i = 0; i <= 3 * fps / 2; i++) {
        FieldEnvironment prev = state.current;
        FieldVisuals_UpdateEnvironment(&state, &rain, TRUE, i == 0, delta);
        assert(state.current.grade.saturation <= prev.grade.saturation);
        assert(state.current.hazeStrength >= prev.hazeStrength);
        assert(prev.grade.saturation - state.current.grade.saturation < 0.006f);
        assert(fabsf(prev.mist.strength - state.current.mist.strength) < 0.009f);
        if (prev.mist.clouds != state.current.mist.clouds)
            assert(prev.mist.strength < 0.001f && state.current.mist.strength < 0.001f);
    }
    assert(fabsf(state.current.grade.saturation - rain.grade.saturation) < 1e-6f);
    assert(fabsf(state.current.mist.strength - rain.mist.strength) < 1e-6f);
    assert(!state.current.mist.clouds);

    // Double back before the sky clears, then load another scene.
    for (int i = 0; i < fps / 2; i++)
        FieldVisuals_UpdateEnvironment(&state, &clear, TRUE, i == 0, delta);
    FieldEnvironment prev = state.current;
    assert(prev.grade.saturation > rain.grade.saturation && prev.grade.saturation < 1);
    FieldVisuals_UpdateEnvironment(&state, &rain, TRUE, TRUE, delta);
    assert(state.current.grade.saturation == prev.grade.saturation);
    assert(state.current.hazeStrength == prev.hazeStrength && state.current.mist.strength == prev.mist.strength);
    FieldVisuals_UpdateEnvironment(&state, &clear, FALSE, FALSE, delta);
    assert(state.current.grade.saturation == 1 && state.current.mist.strength == clear.mist.strength);
}

#define ROLE(name) (FieldVisuals_NightMaterial(name, 0, -1) ? FieldVisuals_NightMaterial(name, 0, -1)->role : FIELD_NIGHT_MATERIAL_NONE)

static void CheckLandingPalette(void)
{
    const u16 white = GX_RGB(31, 31, 31);
    ModelAttributes attrs = { .lightColors = { white }, .diffuseReflectColor = white };
    FieldGrade grade;
    FieldVisuals_IdentityGrade(&grade);
    u16 palette[16] = { 0x1234, white, GX_RGB(24, 7, 8), [15] = white };
    FieldVisuals_LightCharacterPalette(palette, &attrs, &grade, 0);
    assert(palette[1] == white && palette[2] == GX_RGB(24, 7, 8));

    attrs.lightColors[0] = GX_RGB(21, 21, 30);
    FieldVisuals_LightCharacterPalette(palette, &attrs, &grade, 0);
    assert(palette[1] == attrs.lightColors[0]);
    FieldVisuals_Grade(0, FIELD_ATMOSPHERE_PLAIN, 0, &grade);
    palette[1] = palette[15] = white;
    FieldVisuals_LightCharacterPalette(palette, &attrs, &grade, 0);
    u16 night = palette[1];
    assert(palette[0] == 0x1234 && palette[15] == night);
    assert((night & 31) < 21 && (night >> 10) > (night & 31));
    palette[1] = white;
    FieldVisuals_LightCharacterPalette(palette, &attrs, &grade, 0.6f);
    assert((palette[1] & 31) > (night & 31));
}

int main(void)
{
    CheckLandingPalette();
    CheckArenaLighting();
    CheckHaloAlignment();
    CheckRouteDust(30);
    CheckRouteDust(60);
    puts("PASS: ash and sandstorm transitions, reversals and wind at 30 and 60 FPS");
    CheckRouteRain(30);
    CheckRouteRain(60);
    puts("PASS: rain, heavy rain, thunderstorm, reversals and scene resets at 30 and 60 FPS");
    CheckRouteSnow(30);
    CheckRouteSnow(60);
    puts("PASS: snow transitions, reversals and wind speed limits at 30 and 60 FPS");
    CheckRouteLighting(30);
    CheckRouteLighting(60);
    puts("PASS: route lighting blends, reversals and scene resets at 30 and 60 FPS");
    assert(ROLE("h_kage") == FIELD_NIGHT_MATERIAL_SHADOW);
    assert(ROLE("h_kage_lm3") == FIELD_NIGHT_MATERIAL_SHADOW);
    assert(ROLE("h_mado") == FIELD_NIGHT_MATERIAL_WINDOW);
    assert(ROLE("light_a") == FIELD_NIGHT_MATERIAL_SOURCE);
    assert(ROLE("shadowchip_lm2") == FIELD_NIGHT_MATERIAL_SHADOW);
    assert(ROLE("tshadow_lm25") == FIELD_NIGHT_MATERIAL_PAINTED_SHADOW);
    assert(ROLE("conttree_b_lm3") == FIELD_NIGHT_MATERIAL_TREE);
    assert(ROLE("tree04_2_lm3") == FIELD_NIGHT_MATERIAL_TREE);
    assert(ROLE("conttree_t_lm3") == FIELD_NIGHT_MATERIAL_NONE);
    assert(ROLE("dun_shadow_lm3") == FIELD_NIGHT_MATERIAL_NONE);
    assert(ROLE("lamp03") == FIELD_NIGHT_MATERIAL_SOURCE);
    assert(ROLE("c1_o02_lm4") == FIELD_NIGHT_MATERIAL_LAMP);
    assert(ROLE("c1_o02b_lm6") == FIELD_NIGHT_MATERIAL_LAMP);
    assert(ROLE("c1_o02c") == FIELD_NIGHT_MATERIAL_NONE);
    assert(ROLE("lamp010") == FIELD_NIGHT_MATERIAL_NONE);
    assert(FieldVisuals_NightMaterial("light2", 0, -1)->bloom == 0.85f);
    assert(FieldVisuals_NightMaterial("light_a", 0, -1)->bloom == 0.85f);
    assert(FieldVisuals_NightMaterial("c1_o02_lm4", 0, -1)->bloom == 2.0f);
    // Twinleaf and Sandgem house lights are 40% dimmer than elsewhere.
    const FieldNightMaterialInfo *quiet = FieldVisuals_NightMaterial("light", MAP_HEADER_TWINLEAF_TOWN, 22);
    const FieldNightMaterialInfo *town = FieldVisuals_NightMaterial("light", MAP_HEADER_SOLACEON_TOWN, 22);
    assert(quiet->intensity == 0.6f && quiet->bloom == 2.0f * 0.6f && town->intensity == 1);
    assert(FieldVisuals_NightMaterial("light", MAP_HEADER_SANDGEM_TOWN, -1)->intensity == 0.6f);
    // The Cycling Road lenses: only in Route 206's land mesh, not in props there.
    assert(FieldVisuals_NightMaterial("lambert14", MAP_HEADER_ROUTE_206, -1)->role == FIELD_NIGHT_MATERIAL_SOURCE);
    assert(FieldVisuals_NightMaterial("lambert14", MAP_HEADER_ROUTE_206, 5) == NULL);
    assert(FieldVisuals_NightMaterial("lambert14", MAP_HEADER_JUBILIFE_CITY, -1) == NULL);
    // Generic material names are only tagged on the prop that was audited.
    assert(!FieldVisuals_NightMaterial("gyma", 0, 8) && FieldVisuals_NightMaterial("lambert5", 0, 8));
    assert(FieldVisuals_NightMaterial("h_mado", 0, 540)->intensity == 0.55f && FieldVisuals_NightMaterial("h_mado", 0, 9)->intensity == 1);
    assert(FieldVisuals_NightMaterial("c1_s02_4", 0, 13)->role == FIELD_NIGHT_MATERIAL_SCREEN);
    assert(FieldVisuals_NightMaterial("c1_b01_4_lm1", 0, 11)->role == FIELD_NIGHT_MATERIAL_WINDOW);
    assert(!FieldVisuals_NightMaterial("c1_s01_a", 0, 12));
    assert(FieldVisuals_NightMaterial("lambert2", 0, 207)->bloom == FIELD_BLOOM_PEAK);
    assert(FieldVisuals_NightMaterial("c1_b01_4_lm3", 0, 245)->role == FIELD_NIGHT_MATERIAL_WINDOW);
    assert(!FieldVisuals_NightMaterial("c1_b02_1_lm3", 0, 245));
    assert(FieldVisuals_NightMaterial("c1_school_2", 0, 17)->role == FIELD_NIGHT_MATERIAL_EMBLEM);
    assert(FieldVisuals_NightMaterial("lambert3", 0, 223)->role == FIELD_NIGHT_MATERIAL_BEACON);
    assert(FieldVisuals_NightMaterial("lambert3", 0, 452)->bloom == 0.85f);
    assert(FieldVisuals_NightMaterial("lambert2", 0, 207)->role == FIELD_NIGHT_MATERIAL_NEON);
    assert(FieldVisuals_NightMaterial("a", 0, 477)->role == FIELD_NIGHT_MATERIAL_KEYED_WINDOW);
    assert(!FieldVisuals_NightMaterial("lambert2", 0, -1) && !FieldVisuals_NightMaterial("lambert3", 0, 5));
    assert(!FieldVisuals_NightMaterial("a", 0, -1));
    assert(ROLE("light") == FIELD_NIGHT_MATERIAL_SOURCE);
    assert(ROLE("c5_light_lm3") == FIELD_NIGHT_MATERIAL_LAMP);
    assert(ROLE("r206_pol1_lm2") == FIELD_NIGHT_MATERIAL_NONE);
    assert(ROLE("r206_pol2_lm2") == FIELD_NIGHT_MATERIAL_NONE);
    assert(ROLE("h_kageWall") == FIELD_NIGHT_MATERIAL_NONE);
    assert(ROLE("c1_b02_1_lm3") == FIELD_NIGHT_MATERIAL_NONE);
    FieldNightLighting nightState, dayState, previousState;
    FieldVisuals_NightLighting(0, &nightState);
    FieldVisuals_NightLighting(12 * 3600, &dayState);
    assert(nightState.sunIntensity == 0 && nightState.emissionActivation == 1);
    assert(dayState.sunIntensity == 1 && dayState.emissionActivation == 0);
    assert(nightState.directionalShadowStrength < 0.05f);
    assert(nightState.contactShadowStrength > 0.3f);
    assert(nightState.treeShadowStrength > nightState.directionalShadowStrength && nightState.treeShadowStrength < 0.5f);
    assert(dayState.directionalShadowStrength == 1 && dayState.treeShadowStrength == 1);
    // Sun-cast shadows are shortest at noon and lengthen towards sunrise and sunset.
    assert(fabsf(FieldVisuals_SunShadowLength(12 * 3600) - 0.5f) < 0.001f);
    assert(fabsf(FieldVisuals_SunShadowLength(18 * 3600) - 0.9f) < 0.001f);
    for (int hour = 7; hour < 12; hour++)
        assert(FieldVisuals_SunShadowLength(hour * 3600) > FieldVisuals_SunShadowLength((hour + 1) * 3600));
    FieldVisuals_NightLighting(86399, &previousState);
    for (int second = 0; second < 86400; second++) {
        FieldNightLighting state;
        FieldVisuals_NightLighting(second, &state);
        assert(state.sunIntensity >= 0 && state.sunIntensity <= 1);
        assert(state.emissionActivation >= 0 && state.emissionActivation <= 1);
        assert(fabsf(state.sunIntensity - previousState.sunIntensity) < 0.001f);
        assert(fabsf(state.emissionActivation - previousState.emissionActivation) < 0.001f);
        assert(state.moonIntensity >= 0 && state.moonIntensity <= 0.15f);
        previousState = state;
    }
    VecFx16 key = FieldVisuals_OutdoorKeyLight();
    // West/north-facing walls face the light; east/south walls face away.
    assert(key.x > 0 && key.z > 0 && key.y < 0);
    double length = sqrt((double)key.x * key.x + (double)key.y * key.y + (double)key.z * key.z) / FX16_ONE;
    assert(fabs(length - 1) < 0.001);
    MtxFx43 view = {0};
    view._00 = view._11 = view._22 = FX32_ONE;
    MtxFx44 projection = {0};
    projection._00 = projection._11 = FX32_ONE;
    projection._23 = -FX32_ONE;
    VecFx32 tile = {0, 0, -100 * FX32_ONE};
    assert(FieldVisuals_WaterTileVisible(&tile, &view, &projection));
    tile.x = 119 * FX32_ONE; // Guard band retains partially visible shoreline.
    assert(FieldVisuals_WaterTileVisible(&tile, &view, &projection));
    tile.x = 121 * FX32_ONE;
    assert(!FieldVisuals_WaterTileVisible(&tile, &view, &projection));
    projection._00 = FX32_ONE / 2; // Widescreen includes more water.
    tile.x = 200 * FX32_ONE;
    assert(FieldVisuals_WaterTileVisible(&tile, &view, &projection));
    tile.x = 241 * FX32_ONE;
    assert(!FieldVisuals_WaterTileVisible(&tile, &view, &projection));
    tile.x = 0; tile.z = 100 * FX32_ONE;
    assert(!FieldVisuals_WaterTileVisible(&tile, &view, &projection));
    tile.z = 0; // No perspective division at the eye plane.
    assert(!FieldVisuals_WaterTileVisible(&tile, &view, &projection));
    // Preview changes render time only, cycles back to real time, and can reset.
    const int realTime = 13 * 3600 + 123;
    const int previewTimes[] = { 0, 6 * 3600, 12 * 3600, 18 * 3600, realTime };
    assert(FieldVisuals_GetTime(realTime) == realTime);
    assert(strcmp(FieldVisuals_GetTimePreviewName(), "Real time") == 0);
    for (int i = 0; i < sizeof(previewTimes) / sizeof(previewTimes[0]); i++) {
        FieldVisuals_CycleTimePreview();
        assert(FieldVisuals_GetTime(realTime) == previewTimes[i]);
    }
    FieldVisuals_CycleTimePreview();
    assert(strcmp(FieldVisuals_GetTimePreviewName(), "Night (00:00)") == 0);
    assert(FieldVisuals_GetTime(23 * 3600) == 0);
    FieldVisuals_ResetTimePreview();
    assert(FieldVisuals_GetTime(23 * 3600) == 23 * 3600);
    assert(strcmp(FieldVisuals_GetTimePreviewName(), "Real time") == 0);
    assert(FieldVisuals_IsOrdinaryWeather(0));
    assert(FieldVisuals_IsOrdinaryWeather(2));
    assert(FieldVisuals_IsOrdinaryWeather(6));
    // Special weather requires an explicit override before replacing authored fog.
    const int protectedWeather[] = { 7, 9, 10, 12, 14, 15, 16, 23, 26, 32, -1 };
    for (int i = 0; i < sizeof(protectedWeather) / sizeof(protectedWeather[0]); i++) {
        assert(!FieldVisuals_IsOrdinaryWeather(protectedWeather[i]));
    }
    // Actual lighting archives: every second, every boundary and midnight.
    for (int archive = 0; archive < 4; archive++) {
        AreaLightTemplate previous, sample, midnight;
        FieldVisuals_SampleLight(fixtures[archive], counts[archive], 86399, &previous);
        FieldVisuals_SampleLight(fixtures[archive], counts[archive], 0, &midnight);
        for (int seconds = 0; seconds < 86400; seconds++) {
            FieldVisuals_SampleLight(fixtures[archive], counts[archive], seconds, &sample);
            for (int i = 0; i < GX_LIGHTS_COUNT; i++) {
                for (int shift = 0; shift <= 10; shift += 5) {
                    assert(abs(Channel(sample.lightColors[i], shift) - Channel(previous.lightColors[i], shift)) <= 1);
                }
                assert(sample.lightVectors[i].x >= -FX16_ONE && sample.lightVectors[i].x <= FX16_ONE);
                assert(sample.lightVectors[i].y >= -FX16_ONE && sample.lightVectors[i].y <= FX16_ONE);
                assert(sample.lightVectors[i].z >= -FX16_ONE && sample.lightVectors[i].z <= FX16_ONE);
            }
            for (int shift = 0; shift <= 10; shift += 5) {
                assert(abs(Channel(sample.ambientReflectColor, shift) - Channel(previous.ambientReflectColor, shift)) <= 1);
                assert(abs(Channel(sample.emissionColor, shift) - Channel(previous.emissionColor, shift)) <= 1);
            }
            previous = sample;
        }
        FieldVisuals_SampleLight(fixtures[archive], counts[archive], 86400, &sample);
        assert(memcmp(&sample, &midnight, sizeof(sample)) == 0);
        // Constant interior/cave archives must remain constant.
        if (archive != 0) {
            assert(sample.ambientReflectColor == fixtures[archive][0].ambientReflectColor);
        }
    }
    AreaLightTemplate empty;
    FieldVisuals_SampleLight(NULL, 0, 0, &empty);
    assert(empty.validLightsMask == 0);
    AreaLightTemplate singleton;
    FieldVisuals_SampleLight(fixtures[0], 1, 43200, &singleton);
    assert(memcmp(&singleton, fixtures[0], sizeof(singleton)) == 0);

    float priorBrightness = FieldVisuals_TimeBrightness(86399);
    FieldGrade prior, grade;
    FieldVisuals_Grade(86399, FIELD_ATMOSPHERE_PLAIN, 0, &prior);
    for (int seconds = 0; seconds < 86400; seconds++) {
        float brightness = FieldVisuals_TimeBrightness(seconds);
        assert(brightness >= 0.35f && brightness <= 1.0f && fabsf(brightness - priorBrightness) < 0.0001f);
        priorBrightness = brightness;
        // The grade changes continuously, including across midnight.
        FieldVisuals_Grade(seconds, FIELD_ATMOSPHERE_PLAIN, 0, &grade);
        assert(fabsf(grade.exposure - prior.exposure) < 0.001f && fabsf(grade.contrast - prior.contrast) < 0.001f);
        for (int c = 0; c < 3; c++)
            assert(fabsf(grade.shadows[c] - prior.shadows[c]) < 0.001f && fabsf(grade.highlights[c] - prior.highlights[c]) < 0.001f);
        prior = grade;
    }
    // Day is the original look; nights are darker with blue shadows;
    // sunsets have warm light and cool shadows.
    FieldGrade identity;
    FieldVisuals_IdentityGrade(&identity);
    assert(FieldVisuals_IsNaturalCave(FIELD_ATMOSPHERE_CAVE, area_data_053));
    assert(FieldVisuals_IsNaturalCave(FIELD_ATMOSPHERE_CAVE, area_data_072));
    assert(!FieldVisuals_IsNaturalCave(FIELD_ATMOSPHERE_CAVE, area_data_031));
    assert(!FieldVisuals_IsNaturalCave(FIELD_ATMOSPHERE_CAVE, area_data_067)); // Ironworks
    assert(!FieldVisuals_IsNaturalCave(FIELD_ATMOSPHERE_CAVE, area_data_065)); // Snowpoint Temple
    assert(!FieldVisuals_IsNaturalCave(FIELD_ATMOSPHERE_FOREST, area_data_053));
    grade = identity;
    FieldVisuals_DetailGrade(MAP_HEADER_TWINLEAF_TOWN_PLAYER_HOUSE_1F, FALSE, &grade);
    assert(memcmp(&grade, &identity, sizeof(grade)) == 0);
    FieldVisuals_DetailGrade(MAP_HEADER_OREBURGH_GATE_1F, TRUE, &grade);
    assert(grade.shadows[2] > grade.shadows[0] && grade.contrast > 1);
    grade = identity;
    FieldVisuals_DetailGrade(MAP_HEADER_FUEGO_IRONWORKS_BUILDING, FALSE, &grade);
    assert(grade.highlights[0] > grade.highlights[2]);
    grade = identity;
    FieldVisuals_DetailGrade(MAP_HEADER_VALLEY_WINDWORKS_BUILDING, FALSE, &grade);
    assert(grade.highlights[2] > grade.highlights[0]);
    FieldVisuals_Grade(12 * 3600, FIELD_ATMOSPHERE_PLAIN, 0, &grade);
    assert(memcmp(&grade, &identity, sizeof(grade)) == 0);
    FieldVisuals_Grade(0, FIELD_ATMOSPHERE_PLAIN, 0, &grade);
    assert(grade.exposure < 0.8f && grade.shadows[2] > grade.shadows[0]);
    FieldVisuals_Grade(18 * 3600, FIELD_ATMOSPHERE_PLAIN, 0, &grade);
    assert(grade.highlights[0] > grade.highlights[2] && grade.shadows[2] > grade.shadows[0]);
    FieldGrade rain;
    FieldVisuals_Grade(12 * 3600, FIELD_ATMOSPHERE_PLAIN, OVERWORLD_WEATHER_RAINING, &rain);
    assert(rain.saturation < 1 && rain.contrast < 1);

    float day[3], night[3], strength;
    for (int region = FIELD_ATMOSPHERE_PLAIN; region <= FIELD_ATMOSPHERE_COAST; region++) {
        FieldVisuals_Atmosphere(region, 0, 12 * 3600, TRUE, day, &strength);
        assert(strength > 0 && strength <= 0.3f);
        FieldVisuals_Atmosphere(region, 0, 0, TRUE, night, &strength);
        if (region == FIELD_ATMOSPHERE_CAVE) {
            assert(memcmp(day, night, sizeof(day)) == 0);
        } else {
            assert(night[0] < day[0] && night[1] < day[1] && night[2] < day[2]);
        }
    }
    SIM_Config_prj_type defaults = { 0 }, loaded = { 0 };
    SIM_Config_prj_LoadDefaults(&defaults);
    assert(defaults.enhancedDayNight && defaults.regionalAtmosphere && !defaults.antialias3D);
    assert(defaults.correctLighting && defaults.environmentalParticles && defaults.softContactShadows && defaults.castShadows && defaults.waterEffects
        && defaults.weatherEffects);
    assert(defaults.nightLighting && defaults.nightGlows && defaults.emissiveBloom);
    assert(defaults.localScenes && defaults.varyLocalScenes && defaults.rareWorldEvents && defaults.socialInteractions);
    FILE *legacy = fopen("sim_config_prj.ini", "w");
    fputs("[General]\n60Fps=false\n[Cheats]\nWalkThroughWalls=false\n", legacy);
    fclose(legacy);
    loaded = defaults;
    assert(SIM_Config_prj_LoadConfigFile(&loaded));
    assert(!loaded.enable60fps && loaded.enhancedDayNight && loaded.regionalAtmosphere && !loaded.antialias3D);
    assert(loaded.localScenes && loaded.varyLocalScenes && loaded.rareWorldEvents && loaded.socialInteractions);
    loaded.antialias3D = TRUE;
    SIM_Config_prj_SaveConfigFile(&loaded);
    SIM_Config_prj_type enabled = defaults;
    assert(SIM_Config_prj_LoadConfigFile(&enabled) && enabled.antialias3D);
    loaded.nightLighting = loaded.nightGlows = loaded.emissiveBloom = FALSE;
    loaded.localScenes = loaded.varyLocalScenes = loaded.rareWorldEvents = loaded.socialInteractions = FALSE;
    loaded.enhancedDayNight = loaded.regionalAtmosphere = loaded.antialias3D = FALSE;
    loaded.correctLighting = loaded.environmentalParticles = loaded.softContactShadows = loaded.castShadows = loaded.waterEffects = loaded.weatherEffects = FALSE;
    SIM_Config_prj_SaveConfigFile(&loaded);
    SIM_Config_prj_type roundTrip = defaults;
    assert(SIM_Config_prj_LoadConfigFile(&roundTrip));
    assert(!roundTrip.enhancedDayNight && !roundTrip.regionalAtmosphere && !roundTrip.antialias3D);
    assert(!roundTrip.correctLighting && !roundTrip.environmentalParticles && !roundTrip.softContactShadows && !roundTrip.castShadows
        && !roundTrip.waterEffects && !roundTrip.weatherEffects);
    assert(!roundTrip.nightLighting && !roundTrip.nightGlows && !roundTrip.emissiveBloom);
    assert(!roundTrip.localScenes && !roundTrip.varyLocalScenes && !roundTrip.rareWorldEvents && !roundTrip.socialInteractions && roundTrip.townRoutines);
    // World positions come back from clip x, y and w for any camera.
    {
        // A camera tilted 34 degrees down (row vectors), and a perspective
        // projection with clip w = -view z.
        const float sine = 0.5592f, cosine = 0.8290f;
        MtxFx43 view = { { FX32_ONE, 0, 0,
            0, (fx32)(cosine * FX32_ONE), (fx32)(sine * FX32_ONE),
            0, (fx32)(-sine * FX32_ONE), (fx32)(cosine * FX32_ONE),
            -2700 * FX32_ONE, -60 * FX32_ONE, -11800 * FX32_ONE } };
        MtxFx44 projection = { { (fx32)(1.2f * FX32_ONE), 0, 0, 0,
            0, (fx32)(1.6f * FX32_ONE), 0, 0,
            0, 0, (fx32)(-1.002f * FX32_ONE), -FX32_ONE,
            0, 0, (fx32)(-2.002f * FX32_ONE), 0 } };
        float matrix[9], offset[3], camera[3];
        FieldVisuals_WorldFromClip(&view, &projection, matrix, offset, camera);
        const float world[3] = { 2744, 31, 12040 };
        float clip[4] = { 0 };
        for (int j = 0; j < 4; j++) {
            for (int i = 0; i < 3; i++) {
                float v = 0;
                for (int k = 0; k < 3; k++)
                    v += world[k] * view.m[k][i] / 4096.0f;
                clip[j] += (v + view.m[3][i] / 4096.0f) * projection.m[i][j] / 4096.0f;
            }
            clip[j] += projection.m[3][j] / 4096.0f;
        }
        const float c[3] = { clip[0], clip[1], clip[3] };
        for (int i = 0; i < 3; i++) {
            float back = offset[i];
            for (int k = 0; k < 3; k++)
                back += matrix[i * 3 + k] * c[k];
            assert(fabsf(back - world[i]) < 0.05f);
        }
        // The camera is where the view transform is zero.
        for (int i = 0; i < 3; i++) {
            float v = view.m[3][i] / 4096.0f;
            for (int k = 0; k < 3; k++)
                v += camera[k] * view.m[k][i] / 4096.0f;
            assert(fabsf(v) < 0.05f);
        }
    }
    // Ground mist: forest and lake mist peaks at dawn and is gone by noon;
    // snow drifts all day; rain sprays.
    {
        float color[3], dawn, noon, depth;
        FieldVisuals_GroundMist(FIELD_ATMOSPHERE_FOREST, OVERWORLD_WEATHER_CLEAR, 6 * 3600, color, &dawn, &depth);
        FieldVisuals_GroundMist(FIELD_ATMOSPHERE_FOREST, OVERWORLD_WEATHER_CLEAR, 12 * 3600, color, &noon, &depth);
        assert(dawn > 0.4f && noon < 0.1f && depth > 40);
        FieldVisuals_GroundMist(FIELD_ATMOSPHERE_COAST, OVERWORLD_WEATHER_CLEAR, 12 * 3600, color, &noon, &depth);
        assert(noon == 0);
        FieldVisuals_GroundMist(FIELD_ATMOSPHERE_SNOW, OVERWORLD_WEATHER_CLEAR, 12 * 3600, color, &noon, &depth);
        assert(noon > 0.2f && depth < 24);
        FieldVisuals_GroundMist(FIELD_ATMOSPHERE_PLAIN, OVERWORLD_WEATHER_RAINING, 12 * 3600, color, &noon, &depth);
        assert(noon > 0);
        FieldVisuals_GroundMist(FIELD_ATMOSPHERE_PLAIN, OVERWORLD_WEATHER_CLEAR, 12 * 3600, color, &noon, &depth);
        assert(noon == 0);
    }
    assert(ROLE("lgreen_lm3") == FIELD_NIGHT_MATERIAL_PUDDLE_GROUND && ROLE("nsand") == FIELD_NIGHT_MATERIAL_PUDDLE_GROUND);
    assert(ROLE("beach") == FIELD_NIGHT_MATERIAL_PUDDLE_GROUND && ROLE("puddle_b") == FIELD_NIGHT_MATERIAL_POND);
    assert(ROLE("hamabe") == FIELD_NIGHT_MATERIAL_SURF);
    assert(ROLE("ngrass_lm3") == FIELD_NIGHT_MATERIAL_NONE);
    // The light table: without field_lights.txt in the test's folder the
    // built-in copy is used; lamps, prop lights and day maps come from it.
    {
        assert(strstr(FieldLights_Status(), "built-in") != NULL);
        const FieldLamp *lamps;
        int lampCount = FieldLights_Lamps(&lamps), street = 0, down = 0;
        for (int i = 0; i < lampCount; i++) {
            street += lamps[i].kind == FIELD_LIGHT_STREET && lamps[i].map == MAP_HEADER_JUBILIFE_CITY;
            down += lamps[i].kind == FIELD_LIGHT_DOWNLIGHT && lamps[i].map == MAP_HEADER_ROUTE_206;
        }
        assert(street == 16 && down == 12);
        const FieldPropLight *props;
        int propCount = FieldLights_PropLights(&props), beacon = 0;
        for (int i = 0; i < propCount; i++)
            beacon += props[i].prop == 223 && props[i].kind == FIELD_LIGHT_BEACON && props[i].y == 132;
        assert(beacon == 1);
        assert(FieldVisuals_HasDayEmission(MAP_HEADER_ROUTE_227) && !FieldVisuals_HasDayEmission(MAP_HEADER_JUBILIFE_CITY));
        // Houses are homes; the Pokémon Center and the player's house aren't.
        assert(FieldLights_IsHome(56) && FieldLights_IsHome(544) && !FieldLights_IsHome(4) && !FieldLights_IsHome(236) && !FieldLights_IsHome(-1));
        // A table with an error is rejected with its line and leaves the
        // current one in place.
        char error[160] = "";
        assert(!FieldLights_Parse("material sea water\nmaterial h_kage glow\n", error, sizeof(error)));
        assert(strstr(error, "line 2") && strstr(error, "role"));
        assert(!FieldLights_Parse("lamp street NOWHERE 0 0 0\n", error, sizeof(error)) && strstr(error, "map"));
        assert(!FieldLights_Parse("home 1 x\n", error, sizeof(error)) && !FieldLights_Parse("home\n", error, sizeof(error)));
        assert(ROLE("h_kage") == FIELD_NIGHT_MATERIAL_SHADOW);
        // A valid table replaces it: options, map names and first-match order.
        assert(FieldLights_Parse("# test\nmaterial glass window bloom=2 intensity=0.5 map=TWINLEAF_TOWN\n"
                                 "material glass source prop=land\nday_emission JUBILIFE_CITY\n", error, sizeof(error)));
        const FieldNightMaterialInfo *info = FieldVisuals_NightMaterial("glass_lm2", MAP_HEADER_TWINLEAF_TOWN, -1);
        assert(info && info->role == FIELD_NIGHT_MATERIAL_WINDOW && info->bloom == 2 && info->intensity == 0.5f);
        assert(FieldVisuals_NightMaterial("glass", MAP_HEADER_SANDGEM_TOWN, -1)->role == FIELD_NIGHT_MATERIAL_SOURCE);
        assert(FieldVisuals_NightMaterial("glass", MAP_HEADER_SANDGEM_TOWN, 5) == NULL);
        assert(ROLE("h_kage") == FIELD_NIGHT_MATERIAL_NONE && FieldVisuals_HasDayEmission(MAP_HEADER_JUBILIFE_CITY));
        assert(FieldLights_Reload() && ROLE("h_kage") == FIELD_NIGHT_MATERIAL_SHADOW);
    }
    puts("PASS: coherent night state, full-day lighting continuity, midnight, regional palettes and settings round trip");
    return 0;
}
