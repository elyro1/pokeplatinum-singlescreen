#include "port/visuals/field_canopy.h"

#include "field_world_particles.h"

// The light comes from the northwest, like the painted shadows.
#define SLANT_X      0.42f
#define SLANT_Z      0.24f
#define SHAFT_HEIGHT 120
#define SHAFT_PULL   0.16f // Share of the way to the camera.
#define VERTEX_REACH 500 // WorldVertex wraps around beyond 512.

BOOL FieldCanopy_Enabled(const FieldSystem *field)
{
    return PrecipitationEnabled(field);
}

// White-gold by day, amber when the sun is low, blue under the moon.
static void LightColor(float hour, float night, float color[3])
{
    static const float day[3] = { 1.0f, 0.94f, 0.66f }, low[3] = { 1.0f, 0.68f, 0.34f }, moon[3] = { 0.40f, 0.58f, 0.92f };
    float amber = 1 - Smooth(6.5f, 9, hour) * (1 - Smooth(15.5f, 17.5f, hour));
    for (int c = 0; c < 3; c++) {
        float sun = day[c] + (low[c] - day[c]) * amber;
        color[c] = sun + (moon[c] - sun) * night;
    }
}

void FieldCanopy_Begin(FieldSystem *field, float hour, float night)
{
    float light[3], shade[3];
    LightColor(hour, night, light);
    // Night is dark enough already.
    static const float dayShade[3] = { 0.56f, 0.67f, 0.67f }, nightShade[3] = { 0.76f, 0.80f, 0.86f };
    for (int c = 0; c < 3; c++) {
        shade[c] = dayShade[c] + (nightShade[c] - dayShade[c]) * night;
    }
    SIM_SetFieldCanopy(light, shade, 1, SLANT_X, SLANT_Z);

    // Green depth between the far trees in place of the overlay's white fog.
    G3X_SetFog(FALSE, GX_FOGBLEND_COLOR_ALPHA, GX_FOGSLOPE_0x8000, 0);
    float distance = FX_FX32_TO_F32(Camera_GetDistance(field->camera));
    float dim = 1 - 0.62f * night;
    SIM_SetFieldAtmosphere(0.50f * dim, 0.68f * dim, 0.58f * dim, 0.30f, distance - 40, distance + 150);
}

void FieldCanopy_Draw(FieldSystem *field, float hour, float night)
{
    float light[3];
    LightColor(hour, night, light);
    GXRgb color = GX_RGB((int)(31 * light[0]), (int)(31 * light[1]), (int)(31 * light[2]));
    Vec3 origin = BeginWorldParticles(field);
    VecFx32 position = Camera_GetPosition(field->camera);
    Vec3 eye = { position.x / (float)FX32_ONE, position.y / (float)FX32_ONE, position.z / (float)FX32_ONE };
    int cellX = (int)floorf(origin.x / SIM_CANOPY_CELL), cellZ = (int)floorf(origin.z / SIM_CANOPY_CELL);
    int side = ViewSideTiles(field) * 16 / SIM_CANOPY_CELL + 2;
    for (int z = cellZ - 3; z <= cellZ + 3; z++) {
        for (int x = cellX - side; x <= cellX + side; x++) {
            float centerX, centerZ, radius;
            if (!SIM_CanopyPool(x, z, &centerX, &centerZ, &radius)) {
                continue;
            }
            // The pattern is laid out at height 0 and slides along the light.
            float y = origin.y;
            centerX -= SLANT_X * y;
            centerZ -= SLANT_Z * y;
            const float half = radius * 0.72f, top = SHAFT_HEIGHT;
            const float corners[4][4] = { { top, -0.8f, 0, 0 }, { 0, -1, 8, 0 }, { 0, 1, 8, 8 }, { top, 0.8f, 0, 8 } };
            Vec3 points[4];
            BOOL inRange = TRUE;
            for (int i = 0; i < 4; i++) {
                Vec3 *point = &points[i];
                *point = (Vec3) { centerX - SLANT_X * corners[i][0] + corners[i][1] * half, y + corners[i][0], centerZ - SLANT_Z * corners[i][0] };
                // Bring the shaft towards the camera. It looks the same but
                // no longer cuts into the trees it falls between.
                point->x += (eye.x - point->x) * SHAFT_PULL;
                point->y += (eye.y - point->y) * SHAFT_PULL;
                point->z += (eye.z - point->z) * SHAFT_PULL;
                inRange &= fabsf(point->x - origin.x) < VERTEX_REACH && fabsf(point->y - origin.y) < VERTEX_REACH
                    && fabsf(point->z - origin.z) < VERTEX_REACH;
            }
            if (!inRange) {
                continue;
            }
            SIM_SetFieldEffect(36, 0.34f - 0.10f * night);
            G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, 4, 30, GX_POLYGON_ATTR_MISC_FOG);
            G3_Color(color);
            G3_Begin(GX_BEGIN_QUADS);
            for (int i = 0; i < 4; i++) {
                G3_TexCoord((fx32)(corners[i][2] * FX32_ONE), (fx32)(corners[i][3] * FX32_ONE));
                WorldVertex(&origin, points[i].x, points[i].y, points[i].z);
            }
            G3_End();
        }
    }
    EndWorldParticles();
}

void FieldCanopy_End(FieldSystem *field)
{
    FogManager *fog = field->fogMan;
    G3X_SetFog(fog->enabled, fog->mode, fog->slope, fog->offset);
}
