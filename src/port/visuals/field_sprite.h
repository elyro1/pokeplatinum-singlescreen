#ifndef POKEPLATINUM_FIELD_SPRITE_H
#define POKEPLATINUM_FIELD_SPRITE_H

#include "field_world_particles.h"
#include "map_object.h"
#include "overworld_pokemon_assets.h"

// Small scenery sprites face the camera. One world unit per texel.
#define SPRITE_SIZE    32
#define SPRITE_COLORS  16
#define FRAME_BYTES    (SPRITE_SIZE * SPRITE_SIZE / 2)
#define TEXTURE_FRAMES 8
#define TEXTURE_LIMIT  0x4800
#define VERTEX_REACH   480 // World units from the player that G3's vertices can span.
#define RUN_LIMIT      (SPRITE_SIZE * SPRITE_SIZE)

typedef struct {
    u8 x, y, length, color;
} Run;

typedef struct {
    int count;
    Run runs[RUN_LIMIT];
} SpriteFrame;

typedef struct {
    Vec3 origin, right, up, toward, light;
} SpriteView;

static inline SpriteView BeginSpriteView(FieldSystem *field)
{
    const MtxFx43 *camera = NNS_G3dGlbGetCameraMtx();
    return (SpriteView) {
        .origin = BeginWorldParticles(field),
        .right = { camera->_00 / (float)FX32_ONE, camera->_10 / (float)FX32_ONE, camera->_20 / (float)FX32_ONE },
        .up = { camera->_01 / (float)FX32_ONE, camera->_11 / (float)FX32_ONE, camera->_21 / (float)FX32_ONE },
        .toward = { camera->_02 / (float)FX32_ONE, camera->_12 / (float)FX32_ONE, camera->_22 / (float)FX32_ONE },
        .light = AreaLight(field),
    };
}

static inline const u8 *PokemonVariantFrames(u16 graphics, int *side)
{
    static u8 texture[TEXTURE_LIMIT];
    if (graphics == OVERWORLD_POKEMON_INVALID_GFX || (!side && OverworldPokemonAssets_IsLarge(graphics))) {
        return NULL;
    }
    u32 resource = OVERWORLD_POKEMON_RESOURCE_BASE + (graphics - OVERWORLD_POKEMON_GFX_BASE) / 2;
    u32 size = OverworldPokemonAssets_GetResourceSize(resource);
    // Frames, then the normal and the shiny palette, end the file.
    int width = OverworldPokemonAssets_IsLarge(graphics) ? 64 : SPRITE_SIZE;
    if (side) {
        *side = width;
    }
    u32 tail = TEXTURE_FRAMES * width * width / 2 + 2 * SPRITE_COLORS * 2;
    if (size > sizeof(texture) || size < tail || !OverworldPokemonAssets_ReadResource(resource, texture)) {
        return NULL;
    }
    return texture + size - tail;
}

static inline const u8 *PokemonFrames(int species, int *side)
{
    OverworldPokemonAppearance appearance = { .species = species };
    return PokemonVariantFrames(OverworldPokemonAssets_Resolve(&appearance), side);
}

static inline void LoadColors(const u8 *palette, float colors[SPRITE_COLORS][3])
{
    for (int i = 0; i < SPRITE_COLORS; i++) {
        int color = palette[i * 2] | palette[i * 2 + 1] << 8;
        for (int c = 0; c < 3; c++) {
            colors[i][c] = color >> 5 * c & 31;
        }
    }
}

static inline int Texel(const u8 *frame, int x, int y, int side)
{
    if (x < 0 || y < 0 || x >= side || y >= side) {
        return 0;
    }
    return frame[(y * side + x) / 2] >> (x & 1) * 4 & 15;
}

static inline void LoadFrame(const u8 *texels, int side, SpriteFrame *frame)
{
    frame->count = 0;
    for (int y = 0; y < side; y++) {
        for (int x = 0; x < side;) {
            int color = Texel(texels, x, y, side), start = x;
            while (x < side && Texel(texels, x, y, side) == color) {
                x++;
            }
            if (color != 0 && frame->count < RUN_LIMIT) {
                frame->runs[frame->count++] = (Run) { start, y, x - start, color };
            }
        }
    }
}

static inline GXRgb Lit(const SpriteView *view, const float *color)
{
    return GX_RGB((int)(color[0] * view->light.x + 0.5f), (int)(color[1] * view->light.y + 0.5f), (int)(color[2] * view->light.z + 0.5f));
}

static inline void BeginSprite(void)
{
    SIM_SetFieldEffect(0, 0);
    G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, 44, 31, GX_POLYGON_ATTR_MISC_FOG);
    G3_Begin(GX_BEGIN_QUADS);
}

// A row of texels facing the camera; x and y count from p, to the right and up. Front moves it towards the camera.
static inline void FacingRun(const SpriteView *view, Vec3 p, float x, float y, float length, float front)
{
    Vec3 r = view->right, u = view->up, t = view->toward;
    Vec3 center = {
        p.x + r.x * (x + length / 2) + u.x * (y + 0.5f) + t.x * front,
        p.y + r.y * (x + length / 2) + u.y * (y + 0.5f) + t.y * front,
        p.z + r.z * (x + length / 2) + u.z * (y + 0.5f) + t.z * front,
    };
    WorldQuad(&view->origin, center, (Vec3) { r.x * length / 2, r.y * length / 2, r.z * length / 2 }, (Vec3) { u.x / 2, u.y / 2, u.z / 2 });
}

static inline BOOL ObjectNear(FieldSystem *field, float x, float z, float distance)
{
    int index = 0;
    MapObject *object, *player = PlayerAvatar_GetMapObject(field->playerAvatar);
    while (MapObjectMan_FindObjectWithStatus(field->mapObjMan, &object, &index, MAP_OBJ_STATUS_0)) {
        VecFx32 p;
        MapObject_GetPosPtr(object, &p);
        float dx = p.x / (float)FX32_ONE - x, dz = p.z / (float)FX32_ONE - z;
        if (object != player && dx * dx + dz * dz < distance * distance) {
            return TRUE;
        }
    }
    return FALSE;
}

static inline BOOL InReach(const SpriteView *view, Vec3 p)
{
    return fabsf(p.x - view->origin.x) < VERTEX_REACH && fabsf(p.y - view->origin.y) < VERTEX_REACH
        && fabsf(p.z - view->origin.z) < VERTEX_REACH;
}

static inline void DrawFootShadow(const SpriteView *view, Vec3 ground, float height, int id)
{
    float fade = 1 / (1 + height * 0.05f), radius = 5.5f + height * 0.03f;
    if (fade * 0.42f < 0.03f || !InReach(view, ground)) {
        return;
    }
    SIM_SetFieldEffect(1, 0.42f * fade);
    G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, id, 30, GX_POLYGON_ATTR_MISC_FOG);
    G3_Color(GX_RGB(3, 4, 5));
    G3_Begin(GX_BEGIN_QUADS);
    WorldQuad(&view->origin, (Vec3) { ground.x, ground.y + 0.5f, ground.z }, (Vec3) { radius, 0, 0 }, (Vec3) { 0, 0, radius * 0.7f });
    G3_End();
}

#endif
