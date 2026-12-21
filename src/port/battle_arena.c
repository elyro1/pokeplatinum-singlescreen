// The "BW2 Arena Upgrade" setting: BW2's battle arena (src/bwbattle) drawn for a large screen. BW2's backdrop is a
// level disc of ground under a cylinder of sky, with a 64x64 and a 128x64 texture, and its platforms have 16x16 and
// 32x32 ones. Here libntr's arena field effects (SIM_SetArena) shade those same polygons: the textures' colors,
// smoothed, with painted detail textures on top (res/bwbattle/arena), clouds in the sky and their shadows on the
// ground. Grass grows on grassy ground, around the platforms and across the field, and sways in the wind. The
// sea has bands of color and ripples around the battlers, and the rooms' slabs are polished. The
// models' palettes and lighting carry over BW2's palette fades, day times and weathers.
// The ground shader draws a contact shadow beneath each sprite's projected silhouette.
//
// The pixel presets change the scenery resolution independently of sprites and menus.
// Some pixel fields use a panorama and stationary cutouts (arena_scenery.c) in the same camera and lighting.
//
// "Arena reflections" is a setting of its own: the sea and the rooms' floors mirror the sprites that stand on them.
// BW2's view draws the sprites a second time for it, turned over below the ground, between BwArena_BeginMirror and
// BwArena_EndMirror, and libntr shows them where the ground is (field effect 35).
//
// "Battle sprite lighting" is a setting of its own: the sprites take some of the light the arena is lit with.
//
// BW2's view calls BwArena_BeginFrame and BwArena_EndFrame around its stage's and field's draws (btlv_effect.c).
// Between them the models call back before each of their shapes, which picks the effect the shape is drawn with.

#include <nitro.h>
#include <nnsys.h>

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <simulator/sim.h>

#include "bwbattle/bwbattle.h"
#include "bwbattle/bw_adapter.h"
#include "res/text/bank/location_names.h"
#include "port/arena_scenery.h"
#include "port/arena_target.h"
#include "port/visuals/field_visuals.h"
#include "port/config/sim_config_prj.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#include "third_party/stb_image.h"

typedef struct ArenaImage {
    const char *name;
    const unsigned char *data;
    unsigned int size;
} ArenaImage;

#include "arena_textures.inc"

// libntr's arena field effects (SIM_SetArena)
#define ARENA_EFFECT_GROUND 30
#define ARENA_EFFECT_SKY 31
#define ARENA_EFFECT_PLATFORM 32
#define ARENA_EFFECT_GRASS 33
#define ARENA_EFFECT_PLAIN 34 // As BW2 draws it, with the sprites' shadows
#define ARENA_EFFECT_MIRROR 35 // A sprite's image in the ground

// Older libntr builds can still project the new walls over the steel room's floor.
#ifndef SIM_ARENA_SCENE_COURT
#define SIM_ARENA_SCENE_COURT 15
#endif

// Untextured field effects also used by the overworld.
#define ARENA_MOTE 4
#define ARENA_LEAF 5
#define ARENA_SPARK 6
#define ARENA_GLOW 7

// Radius of the batt_stage platform disc at scale 1.
#define ARENA_PLATFORM_RADIUS 5.48f
// With grass around it a platform is drawn up to this share of its radius, where the earth in its middle ends: the
// rest is its rim and outline, which the grass replaces
#define ARENA_PATCH_EDGE 0.80f
// The ground's materials reflect this much of the battle's light (their diffuse and ambient colors together), and
// the sprites take this share of what that leaves
#define ARENA_GROUND_LIGHT 1.8f
#define ARENA_SPRITE_LIGHT 0.55f

enum ArenaGrass {
    ARENA_GRASS_NONE,
    ARENA_GRASS_SPARSE,
    ARENA_GRASS_LUSH,
};

// What a shape of the field's model or of a platform's is
enum ArenaRole {
    ARENA_ROLE_BY_NAME, // In a field's list of shapes: what its texture's name says
    ARENA_ROLE_NONE,    // Drawn as BW2 does
    ARENA_ROLE_GROUND,
    ARENA_ROLE_SKY,
    ARENA_ROLE_SMOOTH,  // Only smoothed: a skyline, a haze
    ARENA_ROLE_PLATFORM,
    ARENA_ROLE_BORDER, // The dark silhouette underneath the stage, including its tufts
    ARENA_ROLE_LEAVES,  // A platform's own tufts, which the grass around it replaces
};

#define ARENA_MAX_SHAPES 4

// How a BW2 field (archive 151, file 1) is drawn. A field that isn't listed is drawn as BW2 does
typedef struct ArenaField {
    u8 field;
    u8 ground;         // SIM_ARENA_GROUND_*
    const char *image; // The ground's detail texture
    float size;        // which covers this many world units
    float strength;
    u8 sky;            // SIM_ARENA_SKY_*
    float cover;       // of clouds
    float cloudBase;   // The height they start at: above the hills a sky's texture has
    u8 grass;          // enum ArenaGrass
    float tip[4];      // The blades' tip color, and how much of it the blades take over the ground's
    // The ground's texture is laid over it as it shows, where the other fields' is a gradient from the horizon
    BOOL mapped;
    // The model's shapes, for a model whose textures' names don't tell (enum ArenaRole)
    u8 shapes[ARENA_MAX_SHAPES];
    // A ground that mirrors (SIMArena.mirror): how much of an image it shows, up to which height of what stands on
    // it, how much ripples break the image up, and 1 if the platforms mirror too
    float mirror[4];
} ArenaField;

static const ArenaField sFields[] = {
    // A grass field
    { 0, SIM_ARENA_GROUND_DETAIL, "grass", 15, 1.00f, SIM_ARENA_SKY_CLOUDS, 0.50f, 1.0f, ARENA_GRASS_LUSH, { 0.72f, 0.90f, 0.30f, 0.22f } },
    // A town
    { 2, SIM_ARENA_GROUND_TILES, "marble", 13, 0.80f, SIM_ARENA_SKY_CLOUDS, 0.45f, 1.0f, ARENA_GRASS_NONE, { 0 } },
    // Caves
    { 4, SIM_ARENA_GROUND_DETAIL, "rock", 19, 2.40f, SIM_ARENA_SKY_PLAIN, 0, 0, ARENA_GRASS_NONE, { 0 } },
    { 5, SIM_ARENA_GROUND_DETAIL, "rock", 19, 2.60f, SIM_ARENA_SKY_PLAIN, 0, 0, ARENA_GRASS_NONE, { 0 } },
    // A forest
    { 6, SIM_ARENA_GROUND_DETAIL, "forest", 15, 0.90f, SIM_ARENA_SKY_PLAIN, 0, 0, ARENA_GRASS_SPARSE, { 0.55f, 0.75f, 0.25f, 0.20f } },
    // A mountain, and the same as a rocky plain
    { 7, SIM_ARENA_GROUND_DETAIL, "dirt", 15, 1.00f, SIM_ARENA_SKY_CLOUDS, 0.40f, 3.0f, ARENA_GRASS_SPARSE, { 0.80f, 0.74f, 0.42f, 0.45f } },
    { 16, SIM_ARENA_GROUND_DETAIL, "dirt", 15, 1.00f, SIM_ARENA_SKY_CLOUDS, 0.40f, 3.0f, ARENA_GRASS_SPARSE, { 0.80f, 0.74f, 0.42f, 0.45f } },
    // The sea
    { 8, SIM_ARENA_GROUND_WATER, NULL, 0, 0, SIM_ARENA_SKY_CLOUDS, 0.50f, 1.0f, ARENA_GRASS_NONE, { 0 },
        .mirror = { 0.70f, 10.0f, 1.0f, 0 } },
    // Rooms with polished floors and platforms
    { 12, SIM_ARENA_GROUND_TILES, "marble", 13, 0.70f, SIM_ARENA_SKY_PLAIN, 0, 0, ARENA_GRASS_NONE, { 0 },
        .mirror = { 0.38f, 7.0f, 0, 1 } },
    { 13, SIM_ARENA_GROUND_TILES, "marble", 13, 0.70f, SIM_ARENA_SKY_PLAIN, 0, 0, ARENA_GRASS_NONE, { 0 },
        .mirror = { 0.38f, 7.0f, 0, 1 } },
    { 14, SIM_ARENA_GROUND_TILES, "marble", 13, 0.70f, SIM_ARENA_SKY_PLAIN, 0, 0, ARENA_GRASS_NONE, { 0 },
        .mirror = { 0.38f, 7.0f, 0, 1 } },
    { 15, SIM_ARENA_GROUND_TILES, "marble", 13, 0.70f, SIM_ARENA_SKY_PLAIN, 0, 0, ARENA_GRASS_NONE, { 0 },
        .mirror = { 0.38f, 7.0f, 0, 1 } },
    { 46, SIM_ARENA_GROUND_TILES, "marble", 13, 0.70f, SIM_ARENA_SKY_PLAIN, 0, 0, ARENA_GRASS_NONE, { 0 },
        .mirror = { 0.38f, 7.0f, 0, 1 } },
    { ARENA_SCENE_CHAMPION_ROOM, SIM_ARENA_GROUND_TILES, "marble", 13, 0.28f, SIM_ARENA_SKY_PLAIN, 0, 0, ARENA_GRASS_NONE, { 0 },
        .mirror = { 0.32f, 7.0f, 0, 1 } },
    // Snow: one texture for the sky's wall and the ground, and lines of falling snow between them
    { 19, SIM_ARENA_GROUND_DETAIL, "snow", 15, 0.90f, SIM_ARENA_SKY_HAZE, 0, 0, ARENA_GRASS_NONE, { 0 }, TRUE,
        { ARENA_ROLE_SMOOTH, ARENA_ROLE_NONE, ARENA_ROLE_GROUND } },
    // An ice cave: a rock floor, and a haze over its wall that has the floor's name
    { 37, SIM_ARENA_GROUND_DETAIL, "rock", 17, 0.80f, SIM_ARENA_SKY_PLAIN, 0, 0, ARENA_GRASS_NONE, { 0 }, TRUE,
        { ARENA_ROLE_SMOOTH, ARENA_ROLE_GROUND, ARENA_ROLE_SMOOTH } },
};

// How a BW2 stage (archive 151, file 2) is drawn; one that isn't listed as BW2 does
typedef struct ArenaStage {
    u8 stage;
    const char *image; // The platforms' detail texture, NULL to only smooth their own
    float size;
    float strength;
    BOOL ring;         // Grass grows around the platforms, on a field that has grass
    // A disc of water. On a field of open water it isn't drawn: the sprites are in the water there, which ripples
    // around them and mirrors them
    BOOL water;
} ArenaStage;

static const ArenaStage sStages[] = {
    { 5, "grass", 9, 0.90f, TRUE },   // Grass
    { 0, "dirt", 9, 0.80f, TRUE },    // Bare earth in grass
    { 1, "sand", 9, 0.80f, FALSE },   // Sand
    { 7, "dirt", 9, 0.80f, FALSE },   // A mountain's earth
    { 4, "rock", 10, 0.80f, FALSE },  // A cave's rock
    { 24, "rock", 10, 0.80f, FALSE }, // Stone
    { 3, "snow", 9, 0.80f, FALSE },   // Snow
    { 8, NULL, 0, 0, FALSE, TRUE },   // Water
};

#define ARENA_MAX_MATERIALS 16
#define ARENA_MAX_TUFTS 6000
// The ground texture's row under a tuft goes into the texture coordinate's whole part, which reaches from -32 to 31
#define ARENA_ROW_BIAS 32

typedef struct ArenaTuft {
    float x, z;
    float width, height;
    float turn; // Of the card away from facing the camera, radians
    s8 seed;
    s8 row;     // The ground texture's row there, less ARENA_ROW_BIAS
    BOOL onGround;
} ArenaTuft;

// Sinnoh uses the same battle background for several different rock
// palettes. Choose by location so a change of floor keeps the same stone.
typedef struct CavePalette {
    float shade[3], light[3];
    GXRgb spill;
} CavePalette;

static const CavePalette *Arena_CavePalette(int label)
{
    static const CavePalette slate = { { 0.95f, 1, 1.55f }, { 0.95f, 0.99f, 1.22f }, GX_RGB(24, 27, 31) };
    static const CavePalette earth = { { 1.26f, 1.04f, 0.82f }, { 1.17f, 1.06f, 0.86f }, GX_RGB(31, 29, 23) };
    static const CavePalette volcanic = { { 1.57f, 0.80f, 0.83f }, { 1.40f, 0.96f, 0.92f }, GX_RGB(31, 23, 22) };
    static const CavePalette indigo = { { 0.78f, 0.87f, 1.52f }, { 0.89f, 0.99f, 1.32f }, GX_RGB(21, 24, 31) };

    switch (label) {
    case LocationNames_Text_OreburghGate:
    case LocationNames_Text_OreburghMine:
    case LocationNames_Text_RavagedPath:
    case LocationNames_Text_ManiacTunnel:
    case LocationNames_Text_RuinManiacCave:
    case LocationNames_Text_VictoryRoad:
    case LocationNames_Text_RockPeakRuins:
        return &earth;
    case LocationNames_Text_StarkMountain:
        return &volcanic;
    case LocationNames_Text_SolaceonRuins:
    case LocationNames_Text_SnowpointTemple:
        return &indigo;
    default:
        return &slate;
    }
}

static struct {
    BOOL active; // Between BeginFrame and EndFrame with the setting on
    const ArenaField *field;
    const ArenaStage *stage;
    NNSG3dRenderObj *fieldModel;
    NNSG3dRenderObj *stageModels[2];
    // What the materials of the field's model (0) and the platforms' (1, 2) are, from their textures' names
    u8 roles[3][ARENA_MAX_MATERIALS];
    const NNSG3dResMdl *groundOf;
    BOOL ring; // Grass stands around the platforms
    BOOL sand; // Beach and desert platforms have a sand lip instead of turf
    const CavePalette *cave;
    BOOL slate; // Draw cave ledges from the scenery atlas
    BOOL mirror; // The ground mirrors the sprites this frame
    BOOL afloat; // The platforms are open water's, and not drawn
    // The ground material as the model last set it, for the grass, which is drawn in its texture and light
    BOOL groundSeen;
    u32 groundDiffAmb, groundSpecEmi, groundPolygonAttr, groundTexImage, groundTexPltt;
    // The images in libntr's texture slots
    const char *images[SIM_ARENA_TEXTURES];
    float platforms[2][4];
    float wind[2];
    float time;
    ArenaLight light;
    ArenaSun sun;
    float visibility;
    BOOL graded;
    BOOL haze;
    u64 startNs;
    // The grass, laid out for a field and its platforms
    ArenaTuft tufts[ARENA_MAX_TUFTS];
    int tuftCount;
    const ArenaField *tuftsField;
    BOOL tuftsRing;
    int scene;
    ArenaTuft props[38 + 18 * 18]; // Perimeter plus at most one per grid cell
    int propCount;
    float tuftsPlatforms[2][4];
    u32 rowsAge;
} sArena;

static const ArenaField *Arena_FindField(unsigned int field)
{
    // The alternate meadow and town have matching ground and sky materials.
    if (field == 1 || field == 3) {
        field--;
    } else if (field == 9 || field == 10) {
        // Desert and beach: the sky textures have vertical streaks.
        static const ArenaField sand = {
            9, SIM_ARENA_GROUND_DETAIL, "sand", 15, 0.8f,
            SIM_ARENA_SKY_BANDED, 0.35f, 1.0f, ARENA_GRASS_NONE
        };
        return &sand;
    } else if (sArena.scene == 18) {
        static const ArenaField sky = {
            .field = 18, .ground = SIM_ARENA_GROUND_PLAIN, .sky = SIM_ARENA_SKY_PLAIN
        };
        return &sky;
    }
    for (int i = 0; i < (int)NELEMS(sFields); i++) {
        if (sFields[i].field == field) {
            return &sFields[i];
        }
    }
    return NULL;
}

static const ArenaStage *Arena_FindStage(unsigned int stage)
{
    for (int i = 0; i < (int)NELEMS(sStages); i++) {
        if (sStages[i].stage == stage) {
            return &sStages[i];
        }
    }
    return NULL;
}

// Decodes an embedded image into one of libntr's slots, unless it is there already
static void Arena_LoadImage(int slot, const char *name)
{
    if (sArena.images[slot] == name) {
        return;
    }
    sArena.images[slot] = name;
    for (int i = 0; name != NULL && i < (int)NELEMS(sArenaImages); i++) {
        if (strcmp(sArenaImages[i].name, name) == 0) {
            int width, height, channels;
            stbi_uc *pixels = stbi_load_from_memory(sArenaImages[i].data, (int)sArenaImages[i].size, &width, &height,
                &channels, 4);

            if (pixels != NULL) {
                SIM_SetArenaTexture(slot, pixels, width, height);
                stbi_image_free(pixels);
                return;
            }
        }
    }
    // None, or one that didn't decode: libntr then keeps to the model's colors
    SIM_SetArenaTexture(slot, NULL, 0, 0);
}

// Use the original floor's relief as a value map. The wall and cutouts
// already contain their own highlights, so only lift the floor's midtones.
// Ease back to the identity grade during moves that fade to a solid color.
static void Arena_GradeCave(BOOL ground)
{
    float v = sArena.visibility;
    float shade[3], light[3];
    for (int i = 0; i < 3; i++) {
        shade[i] = 1 + (sArena.cave->shade[i] - 1) * v;
        light[i] = 1 + (sArena.cave->light[i] - 1) * v;
    }
    float gain = sArena.scene == 4 ? 0.13f : 0.33f;
    SIM_SetFieldGrade(shade, light, ground ? 1 + gain * v : 1, ground ? 1 - v : 1 - 0.75f * v,
        ground ? 1 - 0.30f * v : 1);
    sArena.graded = TRUE;
}

static void Arena_EndLighting(void);

static void Arena_SetEffect(int mode, float phase)
{
    NNS_G3dGeFlushBuffer();
    if (sArena.cave) {
        if (mode == ARENA_EFFECT_GROUND || mode == ARENA_EFFECT_PLATFORM) {
            Arena_GradeCave(TRUE);
        } else if (mode == ARENA_EFFECT_SKY || mode == ARENA_EFFECT_GRASS) {
            Arena_GradeCave(FALSE);
        } else if (mode == ARENA_EFFECT_PLAIN) {
            Arena_EndLighting();
        }
    }
    SIM_SetFieldEffect(mode, phase);
}

static BOOL Arena_NameHas(const NNSG3dResName *name, const char *part)
{
    char text[NNS_G3D_RESNAME_SIZE + 1];

    memcpy(text, name->name, NNS_G3D_RESNAME_SIZE);
    text[NNS_G3D_RESNAME_SIZE] = '\0';
    return strstr(text, part) != NULL;
}

// The backdrops' textures are named for what they show: batt_field* the ground, batt_sky* the sky, batt_sity* a town's
// skyline. Anything else (a cave's brush strokes) stays as it is. A platform is all platform but for its batt_leaf*
// tufts. The materials' own names don't always say
static u8 Arena_RoleOfTexture(const NNSG3dResName *name, BOOL platform)
{
    if (platform) {
        if (Arena_NameHas(name, "batt_bk")) {
            return ARENA_ROLE_BORDER;
        }
        return Arena_NameHas(name, "leaf") ? ARENA_ROLE_LEAVES : ARENA_ROLE_PLATFORM;
    }
    if (Arena_NameHas(name, "field")) {
        return ARENA_ROLE_GROUND;
    }
    if (Arena_NameHas(name, "sky")) {
        return ARENA_ROLE_SKY;
    }
    return Arena_NameHas(name, "sity") ? ARENA_ROLE_SMOOTH : ARENA_ROLE_NONE;
}

static void Arena_ReadRoles(u8 *roles, const NNSG3dResMdl *model, BOOL platform)
{
    const NNSG3dResMat *materials = NNS_G3dGetMat(model);
    const NNSG3dResDict *textures = (const NNSG3dResDict *)((const u8 *)materials + materials->ofsDictTexToMatList);

    memset(roles, platform ? ARENA_ROLE_PLATFORM : ARENA_ROLE_NONE, ARENA_MAX_MATERIALS);
    for (int i = 0; i < textures->numEntry; i++) {
        const NNSG3dResDictTexToMatIdxData *users = NNS_G3dGetResDataByIdx(textures, i);
        const u8 *indices = (const u8 *)materials + users->offset;
        u8 role = Arena_RoleOfTexture(NNS_G3dGetResNameByIdx(textures, i), platform);

        for (int k = 0; k < users->numIdx; k++) {
            if (indices[k] < ARENA_MAX_MATERIALS) {
                roles[indices[k]] = role;
            }
        }
    }
}

// The models call back before each of their shapes (Arena_Hook)
static void Arena_FieldShape(NNSG3dRS *state)
{
    u32 shape = state->c[1];
    u8 role = shape < ARENA_MAX_SHAPES ? sArena.field->shapes[shape] : ARENA_ROLE_BY_NAME;

    if (role == ARENA_ROLE_BY_NAME) {
        role = state->currentMat < ARENA_MAX_MATERIALS ? sArena.roles[0][state->currentMat] : ARENA_ROLE_NONE;
    }
    // The Champion room needs only the base sky and ground of Starry Sky.
    // Skip its scrolling layers, as with the skyline, snow streaks and cave haze.
    if ((sArena.cave && role == ARENA_ROLE_NONE)
        || ((sArena.scene == 2 || sArena.scene == 3) && role == ARENA_ROLE_SMOOTH)
        || (sArena.scene == ARENA_SCENE_CHAMPION_ROOM && shape >= 2)
        || (sArena.scene == 19 && shape == 1) || (sArena.scene == 37 && shape == 2)) {
        state->flag |= NNS_G3D_RSFLAG_SKIP;
        return;
    }
    if (role == ARENA_ROLE_GROUND) {
        const NNSG3dMatAnmResult *material = state->pMatAnmResult;

        if (material != NULL) {
            sArena.groundSeen = TRUE;
            sArena.groundDiffAmb = material->prmMatColor0;
            sArena.groundSpecEmi = material->prmMatColor1;
            sArena.groundPolygonAttr = material->prmPolygonAttr;
            sArena.groundTexImage = material->prmTexImage;
            sArena.groundTexPltt = material->prmTexPltt;
        }
        Arena_SetEffect(ARENA_EFFECT_GROUND, sArena.field->mapped ? 1 : 0);
    } else if (role == ARENA_ROLE_SKY || role == ARENA_ROLE_SMOOTH) {
        if ((sArena.scene == 2 || sArena.scene == 3) && sArena.light.lamps > 0) {
            // The atlas already darkens the walls. Restore the warm
            // channels lost to BW2's night light as the lamps come on.
            int warm = (int)(12 * sArena.light.night * sArena.visibility + 0.5f);
            NNS_G3dGeMaterialColorSpecEmi(0, GX_RGB(warm, warm, warm / 5), FALSE);
        }
        Arena_SetEffect(ARENA_EFFECT_SKY, role == ARENA_ROLE_SMOOTH ? 1 : 0);
    } else {
        Arena_SetEffect(0, 0);
    }
}

static BOOL Arena_IsPixelRoom(void)
{
    return (sArena.scene >= 12 && sArena.scene <= 15) || sArena.scene == 46 || sArena.scene == ARENA_SCENE_CHAMPION_ROOM;
}

static void Arena_StageShape(NNSG3dRS *state)
{
    const u8 *roles = sArena.roles[state->pRenderObj == sArena.stageModels[1] ? 2 : 1];
    u8 role = state->currentMat < ARENA_MAX_MATERIALS ? roles[state->currentMat] : ARENA_ROLE_PLATFORM;

    if (sArena.afloat || sArena.slate || (sArena.sand && role == ARENA_ROLE_BORDER)
        || (role == ARENA_ROLE_LEAVES && (sArena.ring || sArena.sand))) {
        state->flag |= NNS_G3D_RSFLAG_SKIP;
        return;
    }
    BOOL platform = sArena.stage != NULL || Arena_IsPixelRoom() || sArena.scene == 18;
    // Keep the original blue water under the battlers when surfing in a cave.
    if (sArena.cave && sArena.stage && sArena.stage->water) {
        platform = FALSE;
    }
    Arena_SetEffect(platform ? ARENA_EFFECT_PLATFORM : ARENA_EFFECT_PLAIN, sArena.sand ? 1 : 0);
}

// A model that has a callback of its own keeps it and is drawn as BW2 does
static NNSG3dRenderObj *Arena_Hook(void *model, NNSG3dSbcCallBackFunc callback)
{
    NNSG3dRenderObj *object = model;

    if (object == NULL || object->cbFunc != NULL || object->cbInitFunc != NULL) {
        return NULL;
    }
    object->cbFunc = callback;
    object->cbCmd = NNS_G3D_SBC_SHP;
    object->cbTiming = NNS_G3D_SBC_CALLBACK_TIMING_A;
    return object;
}

static void Arena_Unhook(NNSG3dRenderObj *object)
{
    if (object != NULL) {
        object->cbFunc = NULL;
        object->cbCmd = 0;
        object->cbTiming = NNS_G3D_SBC_CALLBACK_TIMING_NONE;
    }
}

// The shader's hash and value noise (g3_fragment.glsl's HashCell and ValueNoise), so the wind that bends the cards
// here is the wind that lights the blades there
static u32 Arena_Hash(int x, int y)
{
    u32 h = (u32)x * 1597334677u ^ (u32)y * 3812015801u;

    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    h ^= h >> 12;
    h *= 0x297a2d39u;
    h ^= h >> 15;
    return h;
}

static float Arena_Noise(float x, float y, float size)
{
    float gx = x / size, gy = y / size;
    int cx = (int)floorf(gx), cy = (int)floorf(gy);
    float fx = gx - cx, fy = gy - cy;

    fx = fx * fx * (3 - 2 * fx);
    fy = fy * fy * (3 - 2 * fy);
    float a = (float)(Arena_Hash(cx, cy) & 1023), b = (float)(Arena_Hash(cx + 1, cy) & 1023);
    float d = (float)(Arena_Hash(cx, cy + 1) & 1023), e = (float)(Arena_Hash(cx + 1, cy + 1) & 1023);

    return ((a + (b - a) * fx) + ((d + (e - d) * fx) - (a + (b - a) * fx)) * fy) / 1023.0f;
}

// ArenaSway in the shader
static float Arena_Sway(float x, float z, float strength)
{
    float gust = Arena_Noise(x - sArena.wind[0] * sArena.time * 5.0f, z - sArena.wind[1] * sArena.time * 5.0f, 9.0f);

    return (gust * gust * 1.6f + 0.12f * sinf(sArena.time * 3.1f + x * 1.7f + z * 2.3f)) * strength;
}

static float Arena_Random(u32 *state)
{
    *state = *state * 1664525u + 1013904223u;
    return (float)(*state >> 8) / (float)(1 << 24);
}

static void Arena_AddTuft(u32 *random, float x, float z, float width, float height)
{
    ArenaTuft *tuft;

    if (sArena.tuftCount >= ARENA_MAX_TUFTS) {
        return;
    }
    tuft = &sArena.tufts[sArena.tuftCount++];
    tuft->x = x;
    tuft->z = z;
    tuft->turn = (Arena_Random(random) - 0.5f) * 0.9f;
    tuft->seed = (s8)((int)(Arena_Random(random) * 64) - 32);
    tuft->row = 0;
    if (sArena.scene == 6) {
        // The second half of the forest atlas holds ground plants. Reserve
        // the occasional bright flower and mushroom for a break in the green.
        int pick = (tuft->seed + 32) % 32;
        // Tiles 8-12 are leaves, 13-14 flowers, and 15 mushrooms.
        tuft->seed = pick < 27 ? 8 + pick % 5 : pick < 31 ? 13 + pick % 2 : 15;
        tuft->height = height * (pick < 27 ? 1.12f : 0.94f);
        tuft->width = width * (pick < 27 ? 1.55f : 1.12f);
        tuft->onGround = TRUE;
    } else {
        tuft->width = width * 1.65f;
        tuft->height = height * 0.72f;
        tuft->onGround = FALSE;
    }
}

static BOOL Arena_OnPlatform(float x, float z, float margin)
{
    for (int i = 0; i < 2; i++) {
        float dx = x - sArena.platforms[i][0], dz = z - sArena.platforms[i][1];
        float radius = sArena.platforms[i][2] * margin;

        if (sArena.platforms[i][3] > 0 && dx * dx + dz * dz < radius * radius) {
            return TRUE;
        }
    }
    return FALSE;
}

// Keep tall scenery on the perimeter, leaving the battle camera room to move.
// Shorter clusters can also sit between and around the two platforms.
static void Arena_PlaceProps(void)
{
    sArena.propCount = 0;
    // Rooms and Starry Sky have no freestanding scenery.
    if (!sArena.scene || Arena_IsPixelRoom() || sArena.scene == 18) {
        return;
    }
    u32 random = 0xf6e03ab9u + sArena.scene;
    BOOL forest = sArena.scene == 6;
    BOOL town = sArena.scene == 2 || sArena.scene == 3;
    BOOL rocks = sArena.scene == 7 || sArena.scene == 16;
    // Split atlases use 0..7 for the perimeter and 8..15 for small details.
    // The caves reserve the last four tiles for the platforms.
    // Keep palms and shells on the dry side of the animated high tide line.
    static const struct {
        int count;
        float minSize, sizeRange;
        float density;
    } split[] = {
        [4] = { 32, 4, 4, 0.21f }, // Rockfalls and loose stones
        [5] = { 33, 4, 4, 0.23f },
        [9] = { 19, 3, 3.5f, 0.29f }, // Cacti, sandstone
        [10] = { 11, 6, 1.5f, 0.25f }, // Palms, shells
        [19] = { 34, 3, 5, 0.24f }, // Firs, snowbanks
    };
    BOOL beach = sArena.scene == 10;
    BOOL splitTiles = sArena.scene < (int)NELEMS(split) && split[sArena.scene].count > 0;
    int count = town ? 20 : forest ? 38 : 28;
    float density = rocks ? 0.46f : 0.25f;
    if (splitTiles) {
        count = split[sArena.scene].count;
        density = split[sArena.scene].density;
    }
    for (int i = 0; i < count; i++) {
        float offset = town ? 0 : Arena_Random(&random) * 0.6f;
        if (beach) {
            offset -= 0.40f;
        } else if (sArena.scene == 9) {
            offset -= 0.50f;
        }
        float angle = (i + offset) * 6.2831853f / count;
        // Keep the approach to the passage clear.
        if (sArena.cave && fabsf(angle - ArenaScenery_CaveBearing()) < 0.16f) {
            continue;
        }
        float radius = town ? 42 : 46 + Arena_Random(&random) * 9;
        float size = 6;
        if (splitTiles) {
            size = split[sArena.scene].minSize + Arena_Random(&random) * split[sArena.scene].sizeRange;
            if (beach) {
                radius = 32 + Arena_Random(&random) * 4;
            }
        } else if (!town) {
            size = (forest ? 11 : 2) + Arena_Random(&random) * (forest ? 5 : 3.5f);
        }
        int tile = (int)(Arena_Random(&random) * (splitTiles || forest ? 8 : 16));
        sArena.props[sArena.propCount++] = (ArenaTuft){
            cosf(angle) * radius, sinf(angle) * radius, size, size * (rocks ? 0.78f : 1), 0, tile, 0, TRUE
        };
    }
    if (forest || town) {
        return;
    }
    for (int z = -44; z < 44; z += 5) {
        for (int x = -44; x < 44; x += 5) {
            float px = x + Arena_Random(&random) * 5;
            float pz = z + Arena_Random(&random) * 5;
            float size = 0.65f + Arena_Random(&random) * 1.6f;
            int tile = (int)(Arena_Random(&random) * 16);
            float d = sqrtf(px * px + pz * pz);
            if (d > (beach ? 37 : 44) || Arena_Random(&random) > density || Arena_OnPlatform(px, pz, 1.2f)) {
                continue;
            }
            if (splitTiles) {
                tile = 8 + tile % (sArena.cave ? ARENA_CAVE_PLATFORM_TILE - 8 : 8);
                if (beach) {
                    size *= 0.68f;
                }
            }
            if (d < 26) {
                size *= 0.60f;
            }
            sArena.props[sArena.propCount++] = (ArenaTuft){ px, pz, size, size * (rocks ? 0.75f : 1), 0, tile, 0, TRUE };
        }
    }
}

// Lays the grass out: rings of tall tufts around the platforms, and tufts across the field that thin out away from
// them. The same field and platforms always give the same grass
static void Arena_PlantGrass(BOOL ring)
{
    const ArenaField *field = sArena.field;
    u32 random = 0x9e3779b9u;
    BOOL forest = sArena.scene == 6;

    sArena.tuftCount = 0;
    sArena.tuftsField = field;
    sArena.tuftsRing = ring;
    memcpy(sArena.tuftsPlatforms, sArena.platforms, sizeof(sArena.tuftsPlatforms));
    sArena.rowsAge = 0;
    if (field == NULL || field->grass == ARENA_GRASS_NONE || sArena.scene == 7 || sArena.scene == 16) {
        return;
    }
    for (int i = 0; ring && i < 2; i++) {
        // Rows from the patch's edge outwards: by its radius, the blades' height, and the room a tuft takes. The
        // outer ones thin out into the field's grass
        static const float sRows[][3] = {
            { ARENA_PATCH_EDGE + 0.04f, 0.80f, 0.50f },
            { ARENA_PATCH_EDGE + 0.28f, 1.10f, 0.58f },
            { ARENA_PATCH_EDGE + 0.57f, 0.80f, 0.85f },
            { ARENA_PATCH_EDGE + 0.94f, 0.50f, 1.80f },
        };
        float radius = sArena.platforms[i][2];

        if (sArena.platforms[i][3] <= 0) {
            continue;
        }
        for (int row = 0; row < (forest ? 2 : (int)NELEMS(sRows)); row++) {
            float around = 2 * 3.14159265f * radius * sRows[row][0];
            int count = (int)(around / (sRows[row][2] * (forest ? 3.6f : 1.8f)));

            for (int n = 0; n < count; n++) {
                float angle = (n + Arena_Random(&random)) * 2 * 3.14159265f / count;
                float scatter = (Arena_Random(&random) - 0.5f) * (forest ? 0.18f : 0.07f);
                float reach = radius * (sRows[row][0] + scatter);
                float height = sRows[row][1] * (0.75f + 0.5f * Arena_Random(&random));

                if (forest) {
                    // Low plants on the near side keep the battler's feet visible.
                    float facing = cosf(angle - 1.2f);
                    if (facing > 0) {
                        height *= 1.0f - 0.52f * facing * facing;
                    }
                }
                Arena_AddTuft(&random, sArena.platforms[i][0] + cosf(angle) * reach,
                    sArena.platforms[i][1] + sinf(angle) * reach, 1.0f + 0.5f * Arena_Random(&random), height);
            }
        }
    }
    // A cell holds a tuft or none: most do near the middle of the arena, fewer and fewer further out. The grass
    // grows in patches, taller in their middle and clumped there, with clearings between them
    float cell = field->grass == ARENA_GRASS_LUSH ? 1.3f : 2.4f;
    float most = field->grass == ARENA_GRASS_LUSH ? 1.00f : forest ? 0.85f : 0.70f;

    if (!forest) {
        cell *= 1.5f;
    }
    for (float z = -64; z < 26; z += cell) {
        for (float x = -56; x < 56; x += cell) {
            float px = x + Arena_Random(&random) * cell, pz = z + Arena_Random(&random) * cell;
            float chance = Arena_Random(&random), size = Arena_Random(&random);
            float away = sqrtf(px * px + (pz + 4) * (pz + 4));
            float patch = Arena_Noise(px + 40, pz + 70, 6.5f) * 0.65f + Arena_Noise(px, pz, 2.6f) * 0.35f;
            float thick = (patch - 0.30f) / 0.30f;

            thick = thick < 0 ? 0 : thick > 1 ? 1 : thick;
            if (chance > most * thick * (1 - (away - 14) / 46) || Arena_OnPlatform(px, pz, ring ? 1.55f : 1.04f)) {
                continue;
            }
            size = size * 0.6f + thick * 0.4f;
            Arena_AddTuft(&random, px, pz, 0.9f + 0.6f * size, 0.36f + 0.55f * size);
            // A thick patch's tufts grow in clumps
            if (thick > 0.6f) {
                float angle = Arena_Random(&random) * 2 * 3.14159265f;
                float reach = (0.3f + 0.4f * Arena_Random(&random)) * cell;
                float qx = px + cosf(angle) * reach, qz = pz + sinf(angle) * reach;
                float scale = 0.8f + 0.3f * Arena_Random(&random);

                if (!Arena_OnPlatform(qx, qz, ring ? 1.55f : 1.04f)) {
                    Arena_AddTuft(&random, qx, qz, 0.8f + 0.6f * size, (0.30f + 0.50f * size) * scale);
                }
            }
        }
    }
}

// Each tuft's row of the ground's texture, from the ground libntr saw drawn this frame. Its texture can move (the
// backdrops animate their texture matrices), so the rows are read again now and then
static void Arena_ReadRows(void)
{
    int rows = 8 << ((sArena.groundTexImage >> 23) & 7);

    for (int i = 0; i < sArena.tuftCount; i++) {
        ArenaTuft *tuft = &sArena.tufts[i];
        float s, t;

        tuft->onGround = SIM_GetArenaGroundCoord(tuft->x, tuft->z, &s, &t);
        if (tuft->onGround) {
            int row = (int)floorf((t - floorf(t)) * rows);

            tuft->row = (s8)((row < 0 ? 0 : row > rows - 1 ? rows - 1 : row) - ARENA_ROW_BIAS);
        }
    }
}

static void Arena_BeginScenery(void)
{
    VecFx32 scale = { 16 * FX32_ONE, 16 * FX32_ONE, 16 * FX32_ONE };
    NNS_G3dGeMtxMode(GX_MTXMODE_PROJECTION);
    NNS_G3dGePushMtx();
    NNS_G3dGeLoadMtx44(NNS_G3dGlbGetProjectionMtx());
    NNS_G3dGeMtxMode(GX_MTXMODE_POSITION_VECTOR);
    NNS_G3dGePushMtx();
    NNS_G3dGeLoadMtx43(NNS_G3dGlbGetCameraMtx());
    // Vertices are in sixteenths of the world's units, to reach across the arena; the light's vectors aren't scaled
    NNS_G3dGeMtxMode(GX_MTXMODE_POSITION);
    NNS_G3dGeScaleVec(&scale);
    NNS_G3dGeMtxMode(GX_MTXMODE_POSITION_VECTOR);
}

static void Arena_EndScenery(void)
{
    NNS_G3dGePopMtx(1);
    NNS_G3dGeMtxMode(GX_MTXMODE_PROJECTION);
    NNS_G3dGePopMtx(1);
    NNS_G3dGeMtxMode(GX_MTXMODE_POSITION_VECTOR);
    NNS_G3dGeFlushBuffer();
}

// Four adjoining cutouts laid flat, just above the ground. Like upright
// scenery they receive both the combatants' shadows and the field fade.
static void Arena_DrawSlate(int width, int height)
{
    for (int i = 0; i < 2; i++) {
        const float *stage = sArena.platforms[i];
        if (stage[3] <= 0) {
            continue;
        }
        for (int part = 0; part < 4; part++) {
            for (int corner = 0; corner < 4; corner++) {
                int u = corner == 1 || corner == 2, v = corner >= 2;
                float x = stage[0] + ((part & 1) + u - 1) * stage[2];
                float z = stage[1] + ((part >> 1) + v - 1) * stage[2];
                // Inset by half a texel to stay on the cutout at the seams.
                NNS_G3dGeTexCoord(((ARENA_CAVE_PLATFORM_TILE + part) * 128 + 1 + 126 * u) * width * (FX32_ONE / 128),
                    (1 + 126 * v) * height * (FX32_ONE / 128));
                NNS_G3dGeVtx((fx16)(x * 256), 8, (fx16)(z * 256));
            }
        }
    }
}

// The grass, as quads in the ground material's texture and light. A card stands on the ground facing the camera,
// turned a little, with its top edge moved by the wind. The texture coordinates aren't the texture's: the shader
// reads the card's seed and the place across it from s, and the ground's row and the height up the card from t
// (field effect 33)
static void Arena_DrawCards(BOOL props)
{
    int count = props ? sArena.propCount : sArena.tuftCount;
    const MtxFx43 *camera = NNS_G3dGlbGetCameraMtx();
    // The camera's right in the world, along the ground
    float rightX = camera->_00 / (float)FX32_ONE, rightZ = camera->_20 / (float)FX32_ONE;
    float length = sqrtf(rightX * rightX + rightZ * rightZ);
    u32 width = 8 << ((sArena.groundTexImage >> 20) & 7);
    u32 height = 8 << ((sArena.groundTexImage >> 23) & 7);
    // Without BW2's texture matrix on the coordinates
    u32 texImage = sArena.groundTexImage & ~(3u << 30);
    // Both faces, opaque, in the ground's light
    u32 polygonAttr = (sArena.groundPolygonAttr & ~((3u << 6) | (31u << 16))) | (3u << 6) | (31u << 16);
    u32 normal = GX_PACK_NORMAL_PARAM(0, FX16_ONE - 1, 0);
    float strength = sArena.scene == 6 ? 0.16f : 1.0f;

    // The whole part of a coordinate has to hold a seed or a row
    if (length < 0.001f || width > (props ? 128 : 64) || (!props && height > 64) || count == 0) {
        return;
    }
    rightX /= length;
    rightZ /= length;
    BOOL cutouts = props || sArena.scene == 6;
    if (!cutouts && sArena.rowsAge++ % 16 == 0) {
        Arena_ReadRows();
    }

    Arena_SetEffect(ARENA_EFFECT_GRASS, cutouts ? 1 : 0);
    NNS_G3dGeBufferOP_N(G3OP_DIF_AMB, &sArena.groundDiffAmb, 1);
    NNS_G3dGeBufferOP_N(G3OP_SPE_EMI, &sArena.groundSpecEmi, 1);
    NNS_G3dGeBufferOP_N(G3OP_POLYGON_ATTR, &polygonAttr, 1);
    NNS_G3dGeBufferOP_N(G3OP_TEXIMAGE_PARAM, &texImage, 1);
    NNS_G3dGeBufferOP_N(G3OP_TEXPLTT_BASE, &sArena.groundTexPltt, 1);
    NNS_G3dGeBegin(GX_BEGIN_QUADS);
    NNS_G3dGeBufferOP_N(G3OP_NORMAL, &normal, 1);
    if (props && sArena.slate) {
        Arena_DrawSlate(width, height);
    }
    for (int i = 0; i < count; i++) {
        const ArenaTuft *tuft = props ? &sArena.props[i] : &sArena.tufts[i];
        float cosTurn, sinTurn, halfX, halfZ, sway, topX, topZ, topY;
        fx32 s0, s1, t0, t1;

        if (!tuft->onGround) {
            continue;
        }
        cosTurn = cosf(tuft->turn);
        sinTurn = sinf(tuft->turn);
        halfX = (rightX * cosTurn - rightZ * sinTurn) * tuft->width * 0.5f;
        halfZ = (rightX * sinTurn + rightZ * cosTurn) * tuft->width * 0.5f;
        // The top leans with the wind and dips as it does
        BOOL rigid = props || (sArena.scene == 6 && tuft->seed == 15);
        sway = rigid ? 0 : Arena_Sway(tuft->x, tuft->z, strength);
        topX = tuft->x + sArena.wind[0] * sway * tuft->height * 0.55f;
        topZ = tuft->z + sArena.wind[1] * sway * tuft->height * 0.55f;
        topY = tuft->height * (1 - 0.12f * sway * sway);
        s0 = (fx32)((tuft->seed + 0.02f) * width * FX32_ONE);
        s1 = (fx32)((tuft->seed + 0.98f) * width * FX32_ONE);
        t0 = (fx32)((tuft->row + 0.02f) * height * FX32_ONE);
        t1 = (fx32)((tuft->row + 0.98f) * height * FX32_ONE);

        NNS_G3dGeTexCoord(s0, t0);
        NNS_G3dGeVtx((fx16)((tuft->x - halfX) * 256), 0, (fx16)((tuft->z - halfZ) * 256));
        NNS_G3dGeTexCoord(s1, t0);
        NNS_G3dGeVtx((fx16)((tuft->x + halfX) * 256), 0, (fx16)((tuft->z + halfZ) * 256));
        NNS_G3dGeTexCoord(s1, t1);
        NNS_G3dGeVtx((fx16)((topX + halfX) * 256), (fx16)(topY * 256), (fx16)((topZ + halfZ) * 256));
        NNS_G3dGeTexCoord(s0, t1);
        NNS_G3dGeVtx((fx16)((topX - halfX) * 256), (fx16)(topY * 256), (fx16)((topZ - halfZ) * 256));
    }
    NNS_G3dGeEnd();
    Arena_SetEffect(0, 0);
}

// BW2 already lights the models. Shape the remaining shadows and highlights
// separately so the canopy can stay dark above a silver clearing.
static void Arena_BeginLighting(void)
{
    float gold = sArena.light.sunset * sArena.visibility;
    float night = sArena.light.night * sArena.visibility;
    BOOL forest = sArena.scene == 6;
    BOOL town = sArena.scene == 2 || sArena.scene == 3;
    sArena.graded = sArena.fieldModel && (gold > 0 || night > 0);
    sArena.haze = sArena.graded && gold > 0 && !sArena.scene;
    if (!sArena.graded) {
        return;
    }

    // At dusk the blue channel already falls sharply in the battle light
    // table. Leave some violet in the shade and turn the brightest greens gold.
    float shadows[] = {
        1 - 0.14f * gold - 0.46f * night,
        1 - 0.16f * gold - 0.28f * night,
        1 + 0.27f * gold + 0.28f * night
    };
    float highlights[] = {
        1 + (town ? 0.12f : 0.39f) * gold - (town ? 0.08f : 0.22f) * night,
        1 + 0.07f * gold - 0.04f * night,
        1 - 0.18f * gold + (forest ? 0.54f : 0.06f) * night
    };
    float saturation = 1 - 0.16f * gold - (forest ? 0.58f : 0.13f) * night;
    SIM_SetFieldGrade(shadows, highlights, 1, saturation, 1 + 0.05f * night);
    if (sArena.haze) {
        // The procedural meadow and open water have no painted sky.
        SIM_SetFieldAtmosphere(1, 0.56f, 0.29f, 0.34f * gold, 34, 105);
    }
}

static void Arena_EndLighting(void)
{
    if (sArena.graded) {
        static const float white[] = { 1, 1, 1 };
        NNS_G3dGeFlushBuffer();
        SIM_SetFieldGrade(white, white, 1, 1, 1);
        sArena.graded = FALSE;
        if (sArena.haze) {
            SIM_SetFieldAtmosphere(0, 0, 0, 0, 0, 1);
        }
    }
}

// Translucent quads in the scenery pass. Each batch shares a material
// and polygon ID. Leave depth intact for the sprites that follow.
static void Arena_BeginOverlay(int effect, float opacity, int id)
{
    Arena_SetEffect(effect, effect == ARENA_GLOW ? 1 : 0.5f);
    NNS_G3dGeTexImageParam(GX_TEXFMT_NONE, GX_TEXGEN_NONE, GX_TEXSIZE_S8, GX_TEXSIZE_T8,
        GX_TEXREPEAT_NONE, GX_TEXFLIP_NONE, GX_TEXPLTTCOLOR0_USE, 0);
    NNS_G3dGePolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, id,
        (int)fmaxf(1, 30 * opacity * sArena.visibility + 0.5f), 0);
    NNS_G3dGeBegin(GX_BEGIN_QUADS);
}

static void Arena_Billboard(float x, float y, float z, float w, float h, float angle, GXRgb color)
{
    const MtxFx43 *view = NNS_G3dGlbGetCameraMtx();
    float c = cosf(angle), s = sinf(angle);
    NNS_G3dGeColor(color);
    for (int i = 0; i < 4; i++) {
        int u = i == 1 || i == 2, v = i >= 2;
        float right = (u ? w : -w) * c - (v ? h : -h) * s;
        float up = (u ? w : -w) * s + (v ? h : -h) * c;
        NNS_G3dGeTexCoord(u * 8 * FX32_ONE, v * 8 * FX32_ONE);
        NNS_G3dGeVtx((fx16)(x * 256 + (right * view->_00 + up * view->_01) / 16),
            (fx16)(y * 256 + (right * view->_10 + up * view->_11) / 16),
            (fx16)(z * 256 + (right * view->_20 + up * view->_21) / 16));
    }
}

// The meadow and sea skies are procedural. Put a stepped disc just
// inside their sky cylinder, with the same bearing as the painted sun.
static void Arena_DrawSun(void)
{
    float light = sArena.sun.opacity;
    if (light <= 0) {
        return;
    }
    float x = sArena.sun.x, z = sArena.sun.z;
    float y = sArena.field->ground == SIM_ARENA_GROUND_WATER ? 3.1f : 5.1f;
    Arena_BeginOverlay(ARENA_GLOW, 0.74f * light, 56);
    Arena_Billboard(x, y, z, 10, 7, 0, GX_RGB(31, 23, 7));
    NNS_G3dGeEnd();
    Arena_BeginOverlay(ARENA_EFFECT_PLAIN, light, 57);
    for (int j = -8; j <= 8; j++) {
        float w = floorf(sqrtf(76 - j * j)) * 0.19f;
        Arena_Billboard(x, y + j * 0.19f, z, w, 0.11f, 0, GX_RGB(31, 29 + j / 5, 16 + j));
    }
    NNS_G3dGeEnd();
}

static void Arena_DrawLightShafts(void)
{
    // Stripes of light through gaps in the canopy. Keep them behind
    // the combatants, and let the existing dappled floor show through.
    float strength = sArena.light.night * 0.18f + sArena.light.sunset * 0.12f;
    if (strength <= 0) {
        return;
    }
    GXRgb color = sArena.light.night > sArena.light.sunset ? GX_RGB(15, 24, 31) : GX_RGB(31, 24, 8);
    Arena_BeginOverlay(ARENA_GLOW, strength, 56);
    for (int i = 0; i < 15; i++) {
        float angle = (i + 0.5f) * 6.2831853f / 15;
        float x = 28 * cosf(angle), z = 28 * sinf(angle);
        float width = 1.5f + 0.45f * sinf(sArena.time * 0.6f + i);
        Arena_Billboard(x, 6, z, width, 9, 0.48f, color);
        Arena_Billboard(x + 2, 6, z, 0.48f, 8, 0.48f, color);
    }
    NNS_G3dGeEnd();
}

enum ArenaParticle {
    POLLEN,
    LEAF,
    FIREFLY,
    DUST,
};

// Sample independent paths from the visual clock, without advancing the
// game's RNG or keeping particles alive across battles. World-space cells
// give the nearer motes more parallax as the camera travels.
static void Arena_DrawMotes(enum ArenaParticle kind, float amount)
{
    if (amount <= 0) {
        return;
    }
    const MtxFx43 *view = NNS_G3dGlbGetCameraMtx();
    int effect = kind == LEAF ? ARENA_LEAF : kind == FIREFLY ? ARENA_SPARK : ARENA_MOTE;
    float time = sArena.time;
    Arena_BeginOverlay(effect, 1, 50 + kind);
    for (int j = -10; j < 6; j++) {
        for (int i = -9; i < 9; i++) {
            u32 seed = Arena_Hash(i + 31 * kind, j);
            // Thin the outer rings so the horizon doesn't fill with specks.
            if (Arena_Random(&seed) * (1 + 0.022f * (i * i + j * j)) >= amount) {
                continue;
            }
            float x = 3.6f * (i + Arena_Random(&seed)), z = 3.6f * (j + Arena_Random(&seed));
            float spin = Arena_Random(&seed) * 6.2831853f;
            float speed = 0.75f + 0.5f * Arena_Random(&seed);
            float t = time * speed;
            float phase = fmodf(Arena_Random(&seed) + t / 9, 1);
            float life = fminf(1, 7 * fminf(phase, 1 - phase));
            float y, angle = 0, aspect = 1;
            float size = 0.060f + 0.05f * Arena_Random(&seed);
            GXRgb color;
            switch (kind) {
            case LEAF:
                // Tumble edge-on, then catch the wind broadside.
                x += 5 * phase + 1.15f * sinf(2 * t + spin);
                z += 2 * phase;
                y = 9 * (1 - phase) + 0.22f * cosf(4 * t + spin);
                angle = 0.9f * sinf(2 * t + spin);
                aspect = 0.28f + 0.55f * fabsf(cosf(3 * t + spin));
                size *= 2.8f;
                color = sArena.light.night > 0.5f ? GX_RGB(9, 21, 21)
                    : spin < 2 || sArena.light.sunset > 0.5f ? GX_RGB(31, 20, 5) : GX_RGB(23, 30, 7);
                break;
            case FIREFLY:
                x += 1.1f * sinf(t + spin);
                z += cosf(t * 0.78f + spin);
                y = 1.2f + 2.4f * Arena_Random(&seed) + 0.65f * sinf(t * 1.55f + spin);
                size *= 1.4f + 0.8f * sinf(3.2f * t + spin);
                color = GX_RGB(30, 31, 8);
                break;
            case POLLEN:
                x += 4 * phase + sinf(t + spin);
                z += 2 * phase;
                y = 1 + 4 * phase + 0.45f * sinf(1.7f * t + spin);
                color = GX_RGB(31, 30, 15);
                break;
            default: // Dust sinks slowly in still cave air.
                x += 0.6f * sinf(t + spin);
                y = 7 * (1 - phase);
                size *= 0.86f;
                color = GX_RGB(24, 28, 31);
                break;
            }
            float depth = -(x * view->_02 + y * view->_12 + z * view->_22 + view->_32) / FX32_ONE;
            if (depth < 6 || y < 0) {
                continue;
            }
            // Fade out near the combatants.
            for (int k = 0; k < 2; k++) {
                const float *platform = sArena.platforms[k];
                if (platform[3] > 0) {
                    float dx = x - platform[0], dz = z - platform[1];
                    life = fminf(life, sqrtf(dx * dx + dz * dz) - 0.75f * platform[2]);
                }
            }
            if (life <= 0) {
                continue;
            }
            // Suppress giant foreground flecks and keep distant ones legible.
            size *= life * fminf((depth - 6) / 10, 0.62f + depth * 0.022f);
            Arena_Billboard(x, y, z, size, size * aspect, angle, color);
        }
    }
    NNS_G3dGeEnd();
}

static void Arena_DrawLamps(void)
{
    const MtxFx43 *view = NNS_G3dGlbGetCameraMtx();
    for (int pass = 0; pass < 2; pass++) {
        BOOL core = pass == 1;
        Arena_BeginOverlay(ARENA_GLOW, (core ? 1 : 0.55f) * sArena.light.lamps, 55 + pass);
        for (int i = 0; i < sArena.propCount; i++) {
            const ArenaTuft *lamp = &sArena.props[i];
            // The lens is on row 50 of a 64-pixel cutout. Bring the halo
            // just in front of it along the view ray to avoid clipping.
            VecFx32 lens = { lamp->x * FX32_ONE, lamp->height * 50 * FX32_ONE / 64, lamp->z * FX32_ONE };
            VecFx32 halo;
            float scale = FieldVisuals_PositionHalo(&lens, view, 0.55f, TRUE, &halo);
            float radius = scale * (core ? 0.48f : 1.6f);
            Arena_Billboard(halo.x / (float)FX32_ONE, halo.y / (float)FX32_ONE, halo.z / (float)FX32_ONE,
                radius, radius, 0, core ? GX_RGB(31, 30, 18) : GX_RGB(31, 20, 6));
            if (!core) {
                Arena_Billboard(lamp->x, 0.12f, lamp->z, 4.5f, 0.68f, 0, GX_RGB(31, 18, 5));
            }
        }
        NNS_G3dGeEnd();
    }
}

// Continue the light from each opening across the ground. Keep the
// spill on the floor plane so the boulders occlude it as the view turns.
static void Arena_DrawCaveLight(void)
{
    BOOL deep = sArena.scene == 5;
    Arena_BeginOverlay(ARENA_GLOW, deep ? 0.43f : 0.78f, 55);
    for (int i = 0; i < ARENA_CAVE_PASSAGES; i++) {
        float angle = ArenaScenery_CaveBearing() + i * (6.2831853f / ARENA_CAVE_PASSAGES);
        float x = cosf(angle), z = sinf(angle);
        // Light suspended just above the threshold softens the horizon.
        Arena_Billboard(x * 70, 0.25f, z * 70, 11, 2.8f, 0, sArena.cave->spill);
        for (int j = 0; j < 4; j++) {
            int u = j == 1 || j == 2, v = j >= 2;
            float radius = v ? 26 : 84;
            float side = (u ? 1 : -1) * 14;
            NNS_G3dGeTexCoord(u * 8 * FX32_ONE, (v ? 8 : 3) * FX32_ONE);
            NNS_G3dGeVtx((fx16)((x * radius - z * side) * 256), 10,
                (fx16)((z * radius + x * side) * 256));
        }
    }
    NNS_G3dGeEnd();
}

static void Arena_DrawAtmosphere(void)
{
    if (sArena.visibility <= 0) {
        return;
    }
    if (sArena.field->grass == ARENA_GRASS_LUSH || sArena.field->ground == SIM_ARENA_GROUND_WATER) {
        Arena_DrawSun();
    } else if (sArena.scene == 6) {
        Arena_DrawLightShafts();
    } else if (sArena.cave) {
        Arena_DrawCaveLight();
    } else if ((sArena.scene == 2 || sArena.scene == 3) && sArena.light.lamps > 0) {
        Arena_DrawLamps();
    }
    if (SIM_Config_prj_GetConfig()->environmentalParticles) {
        if (sArena.scene == 6 || sArena.field->grass == ARENA_GRASS_LUSH) {
            if (sArena.scene == 6) {
                Arena_DrawMotes(LEAF, 0.42f - 0.28f * sArena.light.fireflies);
            }
            Arena_DrawMotes(POLLEN, 0.8f * (1 - sArena.light.fireflies));
            Arena_DrawMotes(FIREFLY, 0.86f * sArena.light.fireflies);
        } else if (sArena.cave) {
            Arena_DrawMotes(DUST, 0.47f);
        } else if (sArena.scene == 37) {
            Arena_DrawMotes(DUST, 0.87f);
        }
    }
    Arena_SetEffect(0, 0);
}

// The silhouette and the ground shader share the same camera-corrected foot position.
static int Arena_LayShadows(const BwArenaFrame *frame, const float eye[3], float shadows[][7])
{
    const MtxFx43 *camera = NNS_G3dGlbGetCameraMtx();
    float rightX = camera->_00 / (float)FX32_ONE, rightZ = camera->_20 / (float)FX32_ONE;
    float right = sqrtf(rightX * rightX + rightZ * rightZ);
    int count = 0;

    if (right < 0.001f) {
        return 0;
    }
    rightX /= right;
    rightZ /= right;
    // Keep BW2's camera-relative cast when the sky has no sun.
    float side = sArena.light.shadowSide;
    float back = sqrtf(1 - side * side);
    // Keep silhouettes legible at the low battle camera angle, even at noon.
    float reach = sArena.light.shadowReach + 0.30f;
    float upX = (rightX * side + rightZ * back) * reach;
    float upZ = (rightZ * side - rightX * back) * reach;

    for (int i = 0; i < frame->shadowCount && count < SIM_ARENA_SHADOWS; i++) {
        const BwArenaShadow *sprite = &frame->shadows[i];
        float x = sprite->x / (float)FX32_ONE, y = sprite->y / (float)FX32_ONE, z = sprite->z / (float)FX32_ONE;
        float width = sprite->width / (float)FX32_ONE, height = sprite->height / (float)FX32_ONE;
        float lift = sprite->lift > 0 ? sprite->lift / (float)FX32_ONE : 0;
        float shift = sprite->shift / (float)FX32_ONE;
        float half = width * 0.46f;
        float *shadow = shadows[count];
        // The nearer platform's height is the ground's
        int stage = frame->stageModels[1] != NULL && (frame->stageModels[0] == NULL
            || abs(sprite->z - frame->stagePos[1][2]) < abs(sprite->z - frame->stagePos[0][2])) ? 1 : 0;
        float ground = frame->stageModels[stage] != NULL ? frame->stagePos[stage][1] / (float)FX32_ONE : 0;

        if (width <= 0 || height <= 0 || sprite->alpha <= 0) {
            continue;
        }
        // The silhouette starts at the sprite's world position, before the contact correction.
        BwArenaCast *cast = sprite->cast;
        cast->baseY = 0;
        float castX = upX, castZ = upZ;
        if (sArena.sun.opacity > 0) {
            float dx = x - sArena.sun.x, dz = z - sArena.sun.z;
            float distance = sqrtf(dx * dx + dz * dz);
            if (distance > 0.001f) {
                // Perspective stretches forward casts. Keep hovering silhouettes on the platform
                // by shifting the anchor from the feet toward the middle of the pose.
                float scale = 0.5f * reach / distance;
                cast->baseY = sprite->bottom + MATH_MIN(sprite->bottom, sprite->height / 2);
                castX = dx * scale;
                castZ = dz * scale;
            }
        }
        // The sprites stand a little above the ground, and are seen from above: the shadow goes where the
        // sprite's foot shows on the ground, which is behind the place under it
        if (eye[1] > y + 0.5f && y > ground) {
            float far = (eye[1] - ground) / (eye[1] - y);

            x = eye[0] + (x - eye[0]) * far;
            z = eye[2] + (z - eye[2]) * far;
        }
        half = (half < 0.5f ? 0.5f : half > 3.4f ? 3.4f : half) * (1 + 0.08f * lift);
        float strength = sArena.light.shadowStrength * sprite->alpha / 31.0f / (1 + 0.35f * lift);
        cast->rightX = rightX * FX32_ONE;
        cast->rightZ = rightZ * FX32_ONE;
        cast->upX = castX * FX32_ONE;
        cast->upZ = castZ * FX32_ONE;
        cast->alpha = (int)(31 * strength * 0.85f * sArena.visibility + 0.5f);

        // A faint, circular contact shadow stays under the feet.
        shadow[0] = x + rightX * shift;
        shadow[1] = z + rightZ * shift;
        shadow[2] = 1;
        shadow[3] = 0;
        shadow[4] = shadow[5] = half * 0.78f;
        shadow[6] = strength * 0.45f;
        count++;
    }
    return count;
}

bool BwArena_BeginFrame(const BwArenaFrame *frame)
{
    const MtxFx44 *projection = NNS_G3dGlbGetProjectionMtx();
    float matrix[9], offset[3], camera[3];
    SIMArena arena;
    BOOL shadows = TRUE;

    sArena.active = FALSE;
    sArena.mirror = FALSE;
    // The arena's shading follows each pixel's world position, which only a perspective view gives
    if (!SIM_Config_prj_GetConfig()->hdBattleArenas || frame->style == BW_ARENA_ORIGINAL
        || projection->_33 != 0 || projection->_23 == 0) {
        return FALSE;
    }
    int height = SIM_Config_prj_GetConfig()->arenaHeight;
    sArena.active = TRUE;
    sArena.fieldModel = NULL;
    int previousScene = sArena.scene;
    sArena.light = ArenaScenery_Light(frame->daySeconds, frame->weather);
    int scene = frame->style == BW_ARENA_CHAMPION_ROOM ? ARENA_SCENE_CHAMPION_ROOM : frame->fieldId;
    sArena.scene = frame->fieldModel != NULL ? ArenaScenery_Load(scene, sArena.light) : 0;
    sArena.field = frame->fieldModel != NULL ? Arena_FindField(scene) : NULL;
    sArena.sun = sArena.field ? ArenaScenery_Sun(scene, sArena.light.sunset) : (ArenaSun){ 0 };
    // Stage 6 is the alternate meadow's grass. Give it the same clearing
    // and grass ring as stage 5 without changing the model.
    BOOL alternateGrass = frame->fieldId == 1 && frame->stageId == 6;
    sArena.stage = Arena_FindStage(alternateGrass ? 5 : frame->stageId);
    sArena.sand = (frame->fieldId == 9 || frame->fieldId == 10) && frame->stageId == 1;
    sArena.cave = sArena.scene == 4 || sArena.scene == 5 ? Arena_CavePalette(BwAdapter_MapLabel()) : NULL;

    if (sArena.startNs == 0) {
        sArena.startNs = SIM_VisualClockNs();
    }
    // Wrapped so that the shader's sums with it keep their precision
    sArena.time = (float)((SIM_VisualClockNs() - sArena.startNs) % 3600000000000ull) / 1e9f;
    sArena.wind[0] = 0.86f;
    sArena.wind[1] = 0.51f;
    for (int i = 0; i < 2; i++) {
        sArena.platforms[i][0] = frame->stagePos[i][0] / (float)FX32_ONE;
        sArena.platforms[i][1] = frame->stagePos[i][2] / (float)FX32_ONE;
        sArena.platforms[i][2] = ARENA_PLATFORM_RADIUS * frame->stageScale[i] / (float)FX32_ONE;
        sArena.platforms[i][3] = frame->stageModels[i] != NULL ? 1 : 0;
    }

    sArena.afloat = sArena.stage != NULL && sArena.stage->water && sArena.field != NULL
        && sArena.field->ground == SIM_ARENA_GROUND_WATER;
    sArena.ring = sArena.scene != 7 && sArena.scene != 16 && sArena.stage != NULL && sArena.stage->ring && sArena.field != NULL
        && sArena.field->grass != ARENA_GRASS_NONE;

    if (sArena.field != NULL) {
        NNSG3dRenderObj *object = frame->fieldModel;

        if (sArena.groundOf != object->resMdl) {
            sArena.groundOf = object->resMdl;
            sArena.groundSeen = FALSE;
        }
        Arena_ReadRoles(sArena.roles[0], object->resMdl, FALSE);
        sArena.fieldModel = Arena_Hook(object, Arena_FieldShape);
    }
    sArena.slate = sArena.cave && sArena.fieldModel && frame->stageId == 4;
    // A platform that isn't listed is still drawn with the sprites' shadows. They stand on the platforms: with one
    // that isn't drawn or can't be shaded, the shadows stay BW2's
    for (int i = 0; i < 2; i++) {
        NNSG3dRenderObj *object = frame->stageModels[i];

        if (object != NULL) {
            Arena_ReadRoles(sArena.roles[1 + i], object->resMdl, TRUE);
        }
        sArena.stageModels[i] = Arena_Hook(object, Arena_StageShape);
        if (sArena.stageModels[i] == NULL) {
            shadows = FALSE;
            if (object != NULL) {
                sArena.slate = FALSE;
            }
        }
    }

    memset(&arena, 0, sizeof(arena));
    arena.time = sArena.time;
    arena.wind[0] = sArena.wind[0];
    arena.wind[1] = sArena.wind[1];
    arena.wind[2] = 1;
    arena.scenery[0] = sArena.scene == ARENA_SCENE_CHAMPION_ROOM ? SIM_ARENA_SCENE_COURT : sArena.scene;
    arena.scenery[2] = frame->fieldFadeColor;
    arena.scenery[1] = (frame->fieldFade < 0 ? 0 : frame->fieldFade > 16 ? 16 : frame->fieldFade) / 16.0f;
    sArena.visibility = 1 - arena.scenery[1];
    memcpy(arena.platforms, sArena.platforms, sizeof(arena.platforms));
    // libntr's 2: a place in open water
    for (int i = 0; sArena.afloat && i < 2; i++) {
        arena.platforms[i][3] *= 2;
    }
    if (sArena.field != NULL) {
        Arena_LoadImage(0, sArena.field->image);
        arena.ground[0] = sArena.field->ground;
        arena.ground[1] = sArena.field->size;
        arena.ground[2] = sArena.field->strength;
        arena.ground[3] = ARENA_GROUND_RADIUS;
        arena.sky[0] = sArena.field->grass == ARENA_GRASS_LUSH
            ? SIM_ARENA_SKY_MEADOW : sArena.field->sky;
        arena.sky[1] = sArena.field->cover;
        arena.sky[2] = sArena.field->cloudBase;
        arena.sky[3] = 1; // Select pixel shading on older libntr builds.
        memcpy(arena.grass, sArena.field->tip, sizeof(arena.grass));
        memcpy(arena.mirror, sArena.field->mirror, sizeof(arena.mirror));
        // A move that fades the arena to a color fades what its ground mirrors
        arena.mirror[0] *= 1 - arena.scenery[1];
    }
    if (sArena.afloat) {
        arena.mirror[3] = 1;
    }
    arena.depth[0] = (float)projection->_22 / (float)projection->_23;
    arena.depth[1] = projection->_32 / (float)FX32_ONE;
    sArena.mirror = sArena.fieldModel != NULL && arena.mirror[0] > 0 && SIM_Config_prj_GetConfig()->arenaReflections;
    // Reflected architecture shares the same switch as the sprite pass.
    if (Arena_IsPixelRoom() && !sArena.mirror) {
        arena.mirror[0] = 0;
    }
    if (sArena.stage != NULL && !sArena.slate) {
        Arena_LoadImage(1, sArena.stage->image);
        arena.platform[0] = sArena.stage->image != NULL ? 1 : 0;
        arena.platform[1] = sArena.stage->size;
        arena.platform[2] = sArena.stage->strength;
        arena.platform[3] = sArena.ring ? ARENA_PATCH_EDGE : 0;
    }
    // Keep the palette and cloud shadows, quiet the fine painted highlights.
    arena.ground[2] *= 0.45f;
    arena.platform[2] *= 0.45f;
    arena.grass[3] = 0.55f;
    FieldVisuals_WorldFromClip(NNS_G3dGlbGetCameraMtx(), projection, matrix, offset, camera);
    if (shadows) {
        arena.shadowCount = Arena_LayShadows(frame, camera, arena.shadows);
    }
    NNS_G3dGeFlushBuffer();
    SIM_SetFieldWorld(matrix, offset, camera, sArena.time);
    SIM_SetArena(&arena);
    ArenaTarget_Begin(height);
    Arena_BeginLighting();

    // The grass belongs to a field and where its platforms stand and show
    if (previousScene != sArena.scene || sArena.tuftsField != sArena.field || sArena.tuftsRing != sArena.ring
        || memcmp(sArena.tuftsPlatforms, sArena.platforms, sizeof(sArena.platforms)) != 0) {
        Arena_PlantGrass(sArena.ring);
        Arena_PlaceProps();
    }
    return shadows;
}

// The sprites aren't lit: BW2 draws them in their own colors in any light. Here they take some of the light that
// falls on the arena's ground, which gives it its night and its dawn
unsigned short BwArena_SpriteColor(unsigned short light, bool lit)
{
    int color[3];

    if (!lit || !SIM_Config_prj_GetConfig()->battleSpriteLighting) {
        return GX_RGB(31, 31, 31);
    }
    for (int i = 0; i < 3; i++) {
        float ground = ((light >> (i * 5)) & 31) / 31.0f * ARENA_GROUND_LIGHT;

        ground = ground > 1 ? 1 : ground;
        color[i] = (int)((1 + (ground - 1) * ARENA_SPRITE_LIGHT) * 31 + 0.5f);
    }
    return GX_RGB(color[0], color[1], color[2]);
}

bool BwArena_BeginMirror(void)
{
    if (!sArena.mirror) {
        return FALSE;
    }
    Arena_SetEffect(ARENA_EFFECT_MIRROR, 0);
    return TRUE;
}

// The image is the sprite turned over about the line on the screen where it stands: BW2 stands its sprites a little
// above the ground, where their feet look right, so that line is the ground's as far as the image goes. libntr takes that
// line's height on the screen (-1 to 1) as the effect's phase: from it and each pixel's place on the ground it tells
// how high up the sprite the pixel's part of the image is
void BwArena_MirrorSprite(int x, int y, int z)
{
    const MtxFx43 *camera = NNS_G3dGlbGetCameraMtx();
    const MtxFx44 *projection = NNS_G3dGlbGetProjectionMtx();
    VecFx32 world = { x, y, z }, view;
    float clipY, clipW;

    MTX_MultVec43(&world, camera, &view);
    clipY = (float)view.x * projection->_01 + (float)view.y * projection->_11 + (float)view.z * projection->_21
        + (float)projection->_31 * FX32_ONE;
    clipW = (float)view.x * projection->_03 + (float)view.y * projection->_13 + (float)view.z * projection->_23
        + (float)projection->_33 * FX32_ONE;
    Arena_SetEffect(ARENA_EFFECT_MIRROR, clipW > 0 ? clipY / clipW : -2);
}

void BwArena_EndMirror(void)
{
    sArena.mirror = FALSE;
    Arena_SetEffect(0, 0);
}

void BwArena_EndFrame(void)
{
    if (!sArena.active) {
        return;
    }
    sArena.active = FALSE;
    Arena_SetEffect(0, 0);
    Arena_Unhook(sArena.fieldModel);
    for (int i = 0; i < 2; i++) {
        Arena_Unhook(sArena.stageModels[i]);
        sArena.stageModels[i] = NULL;
    }
    if (sArena.fieldModel && sArena.groundSeen) {
        Arena_BeginScenery();
        if (sArena.tuftCount) {
            Arena_DrawCards(FALSE);
        }
        if (sArena.propCount) {
            Arena_DrawCards(TRUE);
        }
        Arena_EndLighting();
        Arena_DrawAtmosphere();
        Arena_EndScenery();
    } else {
        Arena_EndLighting();
    }
    sArena.fieldModel = NULL;
    ArenaTarget_End();
}
