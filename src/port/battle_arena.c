// The "HD battle arenas" setting: BW2's battle arena (src/bwbattle) drawn for a large screen. BW2's backdrop is a
// level disc of ground under a cylinder of sky, with a 64x64 and a 128x64 texture, and its platforms have 16x16 and
// 32x32 ones. Here libntr's arena field effects (SIM_SetArena) shade those same polygons: the textures' colors,
// smoothed, with painted detail textures on top (res/bwbattle/arena), clouds in the sky and their shadows on the
// ground. Grass grows on grassy ground, around the platforms and across the field, and sways in the wind. The
// models' palettes and lighting still give all the colors, so BW2's palette fades, day times and weathers carry over.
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

// The grounds' models are discs of this radius at scale 1 (archive 11's batt_stage*), and the backdrops' ground one of
// this radius (batt_bg*)
#define ARENA_PLATFORM_RADIUS 5.48f
#define ARENA_GROUND_RADIUS 85.67f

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
} ArenaField;

static const ArenaField sFields[] = {
    // A grass field
    { 0, SIM_ARENA_GROUND_DETAIL, "grass", 15, 1.00f, SIM_ARENA_SKY_CLOUDS, 0.50f, 1.0f, ARENA_GRASS_LUSH, { 0.72f, 0.90f, 0.30f, 0.22f } },
    // A town
    { 2, SIM_ARENA_GROUND_TILES, "marble", 13, 0.80f, SIM_ARENA_SKY_CLOUDS, 0.45f, 1.0f, ARENA_GRASS_NONE, { 0 } },
    // Caves
    { 4, SIM_ARENA_GROUND_DETAIL, "rock", 17, 1.00f, SIM_ARENA_SKY_PLAIN, 0, 0, ARENA_GRASS_NONE, { 0 } },
    { 5, SIM_ARENA_GROUND_DETAIL, "rock", 17, 1.00f, SIM_ARENA_SKY_PLAIN, 0, 0, ARENA_GRASS_NONE, { 0 } },
    // A forest
    { 6, SIM_ARENA_GROUND_DETAIL, "forest", 15, 0.90f, SIM_ARENA_SKY_PLAIN, 0, 0, ARENA_GRASS_SPARSE, { 0.55f, 0.75f, 0.25f, 0.20f } },
    // A mountain, and the same as a rocky plain
    { 7, SIM_ARENA_GROUND_DETAIL, "dirt", 15, 1.00f, SIM_ARENA_SKY_CLOUDS, 0.40f, 3.0f, ARENA_GRASS_SPARSE, { 0.80f, 0.74f, 0.42f, 0.45f } },
    { 16, SIM_ARENA_GROUND_DETAIL, "dirt", 15, 1.00f, SIM_ARENA_SKY_CLOUDS, 0.40f, 3.0f, ARENA_GRASS_SPARSE, { 0.80f, 0.74f, 0.42f, 0.45f } },
    // The sea
    { 8, SIM_ARENA_GROUND_WATER, NULL, 0, 0, SIM_ARENA_SKY_CLOUDS, 0.50f, 1.0f, ARENA_GRASS_NONE, { 0 } },
    // Rooms: purple, gold, red, grey, and a hall
    { 12, SIM_ARENA_GROUND_TILES, "marble", 13, 0.70f, SIM_ARENA_SKY_PLAIN, 0, 0, ARENA_GRASS_NONE, { 0 } },
    { 13, SIM_ARENA_GROUND_TILES, "marble", 13, 0.70f, SIM_ARENA_SKY_PLAIN, 0, 0, ARENA_GRASS_NONE, { 0 } },
    { 14, SIM_ARENA_GROUND_TILES, "marble", 13, 0.70f, SIM_ARENA_SKY_PLAIN, 0, 0, ARENA_GRASS_NONE, { 0 } },
    { 15, SIM_ARENA_GROUND_TILES, "marble", 13, 0.70f, SIM_ARENA_SKY_PLAIN, 0, 0, ARENA_GRASS_NONE, { 0 } },
    { 46, SIM_ARENA_GROUND_TILES, "marble", 13, 0.70f, SIM_ARENA_SKY_PLAIN, 0, 0, ARENA_GRASS_NONE, { 0 } },
    // Snow: one texture for the sky's wall and the ground, and lines of falling snow between them
    { 19, SIM_ARENA_GROUND_DETAIL, "snow", 15, 0.90f, SIM_ARENA_SKY_PLAIN, 0, 0, ARENA_GRASS_NONE, { 0 }, TRUE,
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
} ArenaStage;

static const ArenaStage sStages[] = {
    { 5, "grass", 9, 0.90f, TRUE },   // Grass
    { 0, "dirt", 9, 0.80f, TRUE },    // Bare earth in grass
    { 1, "sand", 9, 0.80f, FALSE },   // Sand
    { 7, "dirt", 9, 0.80f, FALSE },   // A mountain's earth
    { 4, "rock", 10, 0.80f, FALSE },  // A cave's rock
    { 24, "rock", 10, 0.80f, FALSE }, // Stone
    { 3, "snow", 9, 0.80f, FALSE },   // Snow
};

#define ARENA_MAX_MATERIALS 16
#define ARENA_MAX_TUFTS 2600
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
    // The ground material as the model last set it, for the grass, which is drawn in its texture and light
    BOOL groundSeen;
    u32 groundDiffAmb, groundSpecEmi, groundPolygonAttr, groundTexImage, groundTexPltt;
    // The images in libntr's texture slots
    const char *images[SIM_ARENA_TEXTURES];
    float platforms[2][4];
    float wind[2];
    float time;
    u64 startNs;
    // The grass, laid out for a field and its platforms
    ArenaTuft tufts[ARENA_MAX_TUFTS];
    int tuftCount;
    const ArenaField *tuftsField;
    BOOL tuftsRing;
    float tuftsPlatforms[2][4];
    u32 rowsAge;
} sArena;

static const ArenaField *Arena_FindField(unsigned int field)
{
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

static void Arena_SetEffect(int mode, float phase)
{
    NNS_G3dGeFlushBuffer();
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
        Arena_SetEffect(ARENA_EFFECT_SKY, role == ARENA_ROLE_SMOOTH ? 1 : 0);
    } else {
        Arena_SetEffect(0, 0);
    }
}

static void Arena_StageShape(NNSG3dRS *state)
{
    const u8 *roles = sArena.roles[state->pRenderObj == sArena.stageModels[1] ? 2 : 1];
    u8 role = state->currentMat < ARENA_MAX_MATERIALS ? roles[state->currentMat] : ARENA_ROLE_PLATFORM;

    if (role == ARENA_ROLE_LEAVES && sArena.ring) {
        state->flag |= NNS_G3D_RSFLAG_SKIP;
        return;
    }
    Arena_SetEffect(ARENA_EFFECT_PLATFORM, 0);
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
    tuft->width = width;
    tuft->height = height;
    tuft->turn = (Arena_Random(random) - 0.5f) * 0.9f;
    tuft->seed = (s8)((int)(Arena_Random(random) * 64) - 32);
    tuft->row = 0;
    tuft->onGround = FALSE;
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

// Lays the grass out: rings of tall tufts around the platforms, and tufts across the field that thin out away from
// them. The same field and platforms always give the same grass
static void Arena_PlantGrass(BOOL ring)
{
    const ArenaField *field = sArena.field;
    u32 random = 0x9e3779b9u;

    sArena.tuftCount = 0;
    sArena.tuftsField = field;
    sArena.tuftsRing = ring;
    memcpy(sArena.tuftsPlatforms, sArena.platforms, sizeof(sArena.tuftsPlatforms));
    sArena.rowsAge = 0;
    if (field == NULL || field->grass == ARENA_GRASS_NONE) {
        return;
    }
    for (int i = 0; ring && i < 2; i++) {
        // Three rows, the inner one the tallest, standing just off the platform's edge
        static const float sRows[3][3] = { { 1.00f, 1.25f, 0.55f }, { 1.10f, 1.00f, 0.62f }, { 1.22f, 0.70f, 0.75f } };
        float radius = sArena.platforms[i][2];

        if (sArena.platforms[i][3] <= 0) {
            continue;
        }
        for (int row = 0; row < 3; row++) {
            float around = 2 * 3.14159265f * radius * sRows[row][0];
            int count = (int)(around / sRows[row][2]);

            for (int n = 0; n < count; n++) {
                float angle = (n + Arena_Random(&random)) * 2 * 3.14159265f / count;
                float reach = radius * (sRows[row][0] + (Arena_Random(&random) - 0.5f) * 0.07f);
                float height = sRows[row][1] * (0.75f + 0.5f * Arena_Random(&random));

                Arena_AddTuft(&random, sArena.platforms[i][0] + cosf(angle) * reach,
                    sArena.platforms[i][1] + sinf(angle) * reach, 1.0f + 0.5f * Arena_Random(&random), height);
            }
        }
    }
    // A cell holds a tuft or none: most do near the middle of the arena, fewer and fewer further out
    float cell = field->grass == ARENA_GRASS_LUSH ? 1.9f : 3.4f;
    float most = field->grass == ARENA_GRASS_LUSH ? 0.80f : 0.55f;

    for (float z = -64; z < 26; z += cell) {
        for (float x = -56; x < 56; x += cell) {
            float px = x + Arena_Random(&random) * cell, pz = z + Arena_Random(&random) * cell;
            float chance = Arena_Random(&random), size = Arena_Random(&random);
            float away = sqrtf(px * px + (pz + 4) * (pz + 4));
            float keep = most * (1 - (away - 14) / 46);

            if (chance > keep || Arena_OnPlatform(px, pz, ring ? 1.30f : 1.04f)) {
                continue;
            }
            Arena_AddTuft(&random, px, pz, 0.9f + 0.6f * size, 0.40f + 0.45f * size);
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

// The grass, as quads in the ground material's texture and light. A card stands on the ground facing the camera,
// turned a little, with its top edge moved by the wind. The texture coordinates aren't the texture's: the shader
// reads the card's seed and the place across it from s, and the ground's row and the height up the card from t
// (field effect 33)
static void Arena_DrawGrass(void)
{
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
    VecFx32 scale = { 16 * FX32_ONE, 16 * FX32_ONE, 16 * FX32_ONE };
    float strength = sArena.field->grass == ARENA_GRASS_NONE ? 0 : 1;

    // The whole part of a coordinate has to hold a seed or a row
    if (length < 0.001f || width > 64 || height > 64 || sArena.tuftCount == 0) {
        return;
    }
    rightX /= length;
    rightZ /= length;
    if (sArena.rowsAge++ % 16 == 0) {
        Arena_ReadRows();
    }

    Arena_SetEffect(ARENA_EFFECT_GRASS, 0);
    NNS_G3dGeMtxMode(GX_MTXMODE_PROJECTION);
    NNS_G3dGePushMtx();
    NNS_G3dGeLoadMtx44(NNS_G3dGlbGetProjectionMtx());
    NNS_G3dGeMtxMode(GX_MTXMODE_POSITION_VECTOR);
    NNS_G3dGePushMtx();
    NNS_G3dGeLoadMtx43(camera);
    // Vertices are in sixteenths of the world's units, to reach across the arena; the light's vectors aren't scaled
    NNS_G3dGeMtxMode(GX_MTXMODE_POSITION);
    NNS_G3dGeScaleVec(&scale);
    NNS_G3dGeMtxMode(GX_MTXMODE_POSITION_VECTOR);
    NNS_G3dGeBufferOP_N(G3OP_DIF_AMB, &sArena.groundDiffAmb, 1);
    NNS_G3dGeBufferOP_N(G3OP_SPE_EMI, &sArena.groundSpecEmi, 1);
    NNS_G3dGeBufferOP_N(G3OP_POLYGON_ATTR, &polygonAttr, 1);
    NNS_G3dGeBufferOP_N(G3OP_TEXIMAGE_PARAM, &texImage, 1);
    NNS_G3dGeBufferOP_N(G3OP_TEXPLTT_BASE, &sArena.groundTexPltt, 1);
    NNS_G3dGeBegin(GX_BEGIN_QUADS);
    NNS_G3dGeBufferOP_N(G3OP_NORMAL, &normal, 1);
    for (int i = 0; i < sArena.tuftCount; i++) {
        const ArenaTuft *tuft = &sArena.tufts[i];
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
        sway = Arena_Sway(tuft->x, tuft->z, strength);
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
    NNS_G3dGePopMtx(1);
    NNS_G3dGeMtxMode(GX_MTXMODE_PROJECTION);
    NNS_G3dGePopMtx(1);
    NNS_G3dGeMtxMode(GX_MTXMODE_POSITION_VECTOR);
    Arena_SetEffect(0, 0);
}

void BwArena_BeginFrame(const BwArenaFrame *frame)
{
    const MtxFx44 *projection = NNS_G3dGlbGetProjectionMtx();
    float matrix[9], offset[3], camera[3];
    SIMArena arena;

    sArena.active = FALSE;
    sArena.field = frame->fieldModel != NULL ? Arena_FindField(frame->fieldId) : NULL;
    sArena.stage = Arena_FindStage(frame->stageId);
    // The arena's shading follows each pixel's world position, which only a perspective view gives
    if (!SIM_Config_prj_GetConfig()->hdBattleArenas || (sArena.field == NULL && sArena.stage == NULL)
        || projection->_33 != 0 || projection->_23 == 0) {
        return;
    }
    sArena.active = TRUE;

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

    memset(&arena, 0, sizeof(arena));
    arena.time = sArena.time;
    arena.wind[0] = sArena.wind[0];
    arena.wind[1] = sArena.wind[1];
    arena.wind[2] = 1;
    memcpy(arena.platforms, sArena.platforms, sizeof(arena.platforms));
    if (sArena.field != NULL) {
        Arena_LoadImage(0, sArena.field->image);
        arena.ground[0] = sArena.field->ground;
        arena.ground[1] = sArena.field->size;
        arena.ground[2] = sArena.field->strength;
        arena.ground[3] = ARENA_GROUND_RADIUS;
        arena.sky[0] = sArena.field->sky;
        arena.sky[1] = sArena.field->cover;
        arena.sky[2] = sArena.field->cloudBase;
        memcpy(arena.grass, sArena.field->tip, sizeof(arena.grass));
    }
    if (sArena.stage != NULL) {
        Arena_LoadImage(1, sArena.stage->image);
        arena.platform[0] = sArena.stage->image != NULL ? 1 : 0;
        arena.platform[1] = sArena.stage->size;
        arena.platform[2] = sArena.stage->strength;
    }
    FieldVisuals_WorldFromClip(NNS_G3dGlbGetCameraMtx(), projection, matrix, offset, camera);
    NNS_G3dGeFlushBuffer();
    SIM_SetFieldWorld(matrix, offset, camera, sArena.time);
    SIM_SetArena(&arena);

    // The grass belongs to a field and where its platforms stand and show
    sArena.ring = sArena.stage != NULL && sArena.stage->ring && sArena.field != NULL
        && sArena.field->grass != ARENA_GRASS_NONE;
    if (sArena.tuftsField != sArena.field || sArena.tuftsRing != sArena.ring
        || memcmp(sArena.tuftsPlatforms, sArena.platforms, sizeof(sArena.platforms)) != 0) {
        Arena_PlantGrass(sArena.ring);
    }

    if (sArena.field != NULL) {
        NNSG3dRenderObj *object = frame->fieldModel;

        if (sArena.groundOf != object->resMdl) {
            sArena.groundOf = object->resMdl;
            sArena.groundSeen = FALSE;
        }
        Arena_ReadRoles(sArena.roles[0], object->resMdl, FALSE);
        sArena.fieldModel = Arena_Hook(object, Arena_FieldShape);
    }
    for (int i = 0; sArena.stage != NULL && i < 2; i++) {
        NNSG3dRenderObj *object = frame->stageModels[i];

        if (object != NULL) {
            Arena_ReadRoles(sArena.roles[1 + i], object->resMdl, TRUE);
        }
        sArena.stageModels[i] = Arena_Hook(object, Arena_StageShape);
    }
}

void BwArena_EndFrame(void)
{
    if (!sArena.active) {
        return;
    }
    sArena.active = FALSE;
    Arena_SetEffect(0, 0);
    Arena_Unhook(sArena.fieldModel);
    sArena.fieldModel = NULL;
    for (int i = 0; i < 2; i++) {
        Arena_Unhook(sArena.stageModels[i]);
        sArena.stageModels[i] = NULL;
    }
    if (sArena.field != NULL && sArena.field->grass != ARENA_GRASS_NONE && sArena.groundSeen) {
        Arena_DrawGrass();
    }
}
