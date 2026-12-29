#include "port/visuals/field_leaves.h"

#include "constants/heap.h"
#include "constants/items.h"
#include "constants/map_object.h"
#include "constants/narc.h"

#include "port/gameplay/wild_foraging.h"

#include "field_tumbling.h"
#include "heap.h"
#include "item.h"
#include "map_object_move.h"
#include "narc.h"
#include "overworld_encounters.h"

#include "res/graphics/battle/particles/battle_particles.naix"

#define LEAF_LIMIT  96
#define LEAF_SHAPES 2
// The battle art is three times the overworld's scale. This part of its
// 32x32 texture lines the shrunken texels up with the outline and stem.
#define LEAF_SHRINK       3
#define LEAF_LEFT         10
#define LEAF_TOP          2
#define LEAF_WIDTH        4
#define LEAF_HEIGHT       9
#define REST_SECONDS      0.9f
#define SHED_REST_SECONDS 1.8f

static TumbleShape sShapes[LEAF_SHAPES];
static int sShapesState; // 0 not loaded, 1 ready, -1 unreadable.

// The leaves are Razor Leaf's first two textures: a whole leaf and a torn one.
static BOOL LoadShapes(void)
{
    if (sShapesState) {
        return sShapesState > 0;
    }
    sShapesState = -1;
    u32 size = NARC_GetMemberSizeByIndexPair(NARC_INDEX_WAZAEFFECT__EFFECTDATA__WAZA_PARTICLE, razor_leaf_spa);
    u8 *spa = NARC_AllocAndReadWholeMemberByIndexPair(NARC_INDEX_WAZAEFFECT__EFFECTDATA__WAZA_PARTICLE, razor_leaf_spa, HEAP_ID_FIELD1);
    if (!spa) {
        return FALSE;
    }
    int loaded = 0;
    for (; loaded < LEAF_SHAPES; loaded++) {
        const u8 *palette;
        u32 colors;
        const u8 *texels = SpaTexture(spa, size, loaded, &palette, &colors);
        if (!texels) {
            break;
        }
        sShapes[loaded] = (TumbleShape) { .width = LEAF_WIDTH, .height = LEAF_HEIGHT };
        // The black outline is too harsh at this size.
        ShrinkTexture(texels, palette, colors, LEAF_LEFT, LEAF_TOP, LEAF_SHRINK, 8, &sShapes[loaded]);
    }
    Heap_Free(spa);
    if (loaded == LEAF_SHAPES) {
        sShapesState = 1;
    }
    return sShapesState > 0;
}

// A leaf's flight depends only on its seed and age, so it holds its course
// as the camera moves. FALSE once it is gone.
static BOOL PoseBlownLeaf(FieldSystem *field, u32 seed, float startX, float startZ, float hint, float age, float gust, TumblePose *pose)
{
    float flight = 2.5f + 1.7f * Random(seed, 1);
    if (age >= flight + REST_SECONDS) {
        return FALSE;
    }
    float u = fminf(age / flight, 1);
    // Carried off at the gust's speed, then slowing as it comes down.
    float speed = 46 + 34 * gust + 22 * Random(seed, 2);
    float distance = speed * flight * (u - 0.45f * u * u);
    float heading = 0.7f * (Random(seed, 3) - 0.4f);
    float windX = -cosf(heading), windZ = sinf(heading);
    float reach = speed * flight * 0.55f;
    float startY, endY;
    if (!GroundHeight(field, startX, startZ, hint, &startY)) {
        return FALSE;
    }
    float endX = startX + windX * reach, endZ = startZ + windZ * reach;
    BOOL lands = LandingHeight(field, endX, endZ, startY, &endY);
    if (!lands) {
        endY = startY;
    }

    float airborne = Smooth(0, 0.12f, u) * (1 - Smooth(0.78f, 1, u));
    float swing = TAU * (Random(seed, 4) + age / (1.1f + 0.7f * Random(seed, 5)));
    float x = startX + windX * distance + airborne * 3 * sinf(swing);
    float z = startZ + windZ * distance + airborne * 5 * cosf(swing * 0.7f);
    float height = 1 + (15 + 15 * Random(seed, 6) + 12 * gust) * sinf(0.5f * TAU * powf(u, 0.6f)) + airborne * 1.8f * cosf(2 * swing);
    // Some leaves loop once in the eddy behind the gust.
    if (Random(seed, 7) < 0.35f) {
        float start = 0.22f + 0.2f * Random(seed, 8);
        float loop = TAU * Smooth(start, start + 0.32f, u);
        float radius = 5 + 4 * Random(seed, 9);
        x += windX * radius * sinf(loop);
        height += radius * (1 - cosf(loop));
    }
    pose->height = fmaxf(height, 0.4f);
    pose->position = (Vec3) { x, startY + (endY - startY) * Smooth(0.15f, 1, u) + pose->height, z };

    // Tumble about the long axis in half turns, so it ends up lying flat.
    float turns = 3 + floorf(5 * Random(seed, 10));
    float roll = 0.5f * TAU * turns * (1 - powf(1 - u, 1.4f)) * (Random(seed, 11) < 0.5f ? -1 : 1);
    float pitch = airborne * 0.85f * sinf(swing + 1);
    float yaw = TAU * Random(seed, 12) + 2.4f * (Random(seed, 13) - 0.5f) * flight * u + airborne * 0.4f * sinf(swing * 0.6f);
    OrientTumble(pose, yaw, pitch, roll);

    pose->opacity = Smooth(0, 0.18f, age);
    // Over water, trees and ledges it blows away rather than landing.
    pose->opacity *= lands ? 1 - Smooth(flight + REST_SECONDS * 0.4f, flight + REST_SECONDS, age) : 1 - Smooth(0.6f, 0.9f, u);
    return pose->opacity > 0.03f;
}

// A leaf shed by a tree in still air: it swings from side to side on the way
// down, tilting into each swing, and lies on the forest floor for a while.
static BOOL PoseShedLeaf(FieldSystem *field, u32 seed, float startX, float startZ, float hint, float age, TumblePose *pose)
{
    float flight = 4.5f + 2 * Random(seed, 1);
    if (age >= flight + SHED_REST_SECONDS) {
        return FALSE;
    }
    float u = fminf(age / flight, 1);
    float driftX = -10 - 24 * Random(seed, 2), driftZ = -4 + 30 * Random(seed, 3);
    float ground;
    // Under the trees nobody would see it land.
    if (!LandingHeight(field, startX + driftX, startZ + driftZ, hint, &ground)) {
        return FALSE;
    }
    float airborne = Smooth(0, 0.1f, u) * (1 - Smooth(0.86f, 1, u));
    float swing = TAU * (Random(seed, 4) + age / (1.7f + 0.8f * Random(seed, 5)));
    float swingYaw = 0.9f * (Random(seed, 6) - 0.5f);
    float sway = airborne * (5 + 4 * Random(seed, 7)) * sinf(swing);
    // Lowest in the middle of each swing.
    pose->height = fmaxf(0.4f, 0.5f + (36 + 20 * Random(seed, 8)) * (1 - u) - airborne * 1.8f * cosf(2 * swing));
    pose->position = (Vec3) {
        startX + driftX * u + sway * cosf(swingYaw), ground + pose->height, startZ + driftZ * u + sway * sinf(swingYaw)
    };

    float roll = airborne * 0.9f * sinf(swing);
    if (Random(seed, 9) < 0.3f) {
        // A few spin down instead.
        roll = 0.5f * TAU * (4 + floorf(4 * Random(seed, 10))) * u;
    }
    float yaw = TAU * Random(seed, 11) + 1.8f * (Random(seed, 12) - 0.5f) * flight * u;
    OrientTumble(pose, yaw, airborne * 0.5f * cosf(swing), roll);
    pose->opacity = Smooth(0, 0.5f, age) * (1 - Smooth(flight + SHED_REST_SECONDS * 0.5f, flight + SHED_REST_SECONDS, age));
    return pose->opacity > 0.03f;
}

static void DrawLeaf(const TumblePose *pose, const Vec3 *origin, u32 seed, int id)
{
    // Lighter and yellower than the art, whose green vanishes against the
    // tall grass. The last one has turned gold and is rare.
    static const float colors[][3] = { { 22, 30, 9 }, { 26, 31, 10 }, { 17, 29, 9 }, { 31, 26, 9 } };
    const float *color = colors[(int)(Random(seed, 20) * 3.3f)];
    const TumbleShape *shape = &sShapes[Random(seed, 21) < 0.25f];
    // Catches the northwest sun as it turns; the underside is paler.
    float facing = -0.42f * pose->normal.x + 0.80f * pose->normal.y - 0.42f * pose->normal.z;
    float light = 0.92f + 0.22f * fabsf(facing);
    float pale = facing < 0 ? 2.5f : 0;

    BeginTumbleTexels(pose, id);
    for (int y = 0; y < shape->height; y++) {
        for (int x = 0; x < shape->width; x++) {
            float tone = shape->tones[y][x] * light;
            if (tone <= 0) {
                continue;
            }
            G3_Color(GX_RGB(Shade((color[0] + pale) * tone), Shade(color[1] * tone), Shade((color[2] + pale) * tone)));
            DrawTumbleTexel(pose, shape, origin, x, y);
        }
    }
    G3_End();
}

// Rolls this tile's dice for the current cycle and places its leaf, if any.
static BOOL TileLeaf(FieldSystem *field, int x, int z, float time, float hint, BOOL forest, u32 *seed, TumblePose *pose)
{
    u8 behavior = TileBehavior(field, x, z);
    if (behavior == 255) {
        return FALSE;
    }
    BOOL source = forest ? TerrainCollisionManager_CheckCollision(field, x, z) && !TileBehavior_IsSurfable(behavior)
                         : TileBehavior_IsTallGrass(behavior) || TileBehavior_IsVeryTallGrass(behavior);
    if (!source) {
        return FALSE;
    }
    // A cycle outlasts any leaf, so none is cut off by the next.
    u32 tile = (u32)x * 0x1f123bb5u ^ (u32)z * 0x5f356495u;
    float period = (forest ? 8.4f : 5.2f) + 2 * Random(tile, 30);
    float cycles = time / period + Random(tile, 31);
    float cycle = floorf(cycles);
    float age = (cycles - cycle) * period;
    *seed = tile + (u32)cycle * 0x9e3779b9u;
    float startX = (x + 0.15f + 0.7f * Random(*seed, 32)) * 16, startZ = (z + 0.15f + 0.7f * Random(*seed, 33)) * 16;
    if (forest) {
        return Random(*seed, 34) < 0.7f && PoseShedLeaf(field, *seed, startX, startZ, hint, age, pose);
    }
    float gust = Gust(startX, startZ, time - age);
    return Random(*seed, 34) < 0.06f + 0.9f * gust && PoseBlownLeaf(field, *seed, startX, startZ, hint, age, gust, pose);
}

int FieldLeaves_Draw(FieldSystem *field, float time, BOOL forest)
{
    if (!LoadShapes()) {
        return 0;
    }
    Vec3 origin = BeginWorldParticles(field);
    int tileX = (int)floorf(origin.x / 16), tileZ = (int)floorf(origin.z / 16), side = ViewSideTiles(field);
    const MtxFx43 *camera = NNS_G3dGlbGetCameraMtx();
    Vec3 view = { camera->_02 / (float)FX32_ONE, camera->_12 / (float)FX32_ONE, camera->_22 / (float)FX32_ONE };
    int drawn = 0;
    // Look further upwind: leaves from grass off screen blow into view.
    for (int z = tileZ - 14; z <= tileZ + 10; z++) {
        for (int x = tileX - side; x <= tileX + side + 10 && drawn < LEAF_LIMIT; x++) {
            u32 seed;
            TumblePose pose;
            if (!TileLeaf(field, x, z, time, origin.y, forest, &seed, &pose) || !PointVisible(field, pose.position)) {
                continue;
            }
            KeepOpen(&pose, view);
            int id = 50 + drawn % 13;
            float ground;
            if (GroundHeight(field, pose.position.x, pose.position.z, origin.y, &ground) && ground < pose.position.y) {
                DrawTumbleShadow(&pose, &origin, ground, 1, id);
            }
            DrawLeaf(&pose, &origin, seed, id);
            drawn++;
        }
    }
    EndWorldParticles();
    return drawn;
}

// The same 24x24 art as in the Bag, in a 32x32 sheet.
#define FRUIT_SIZE 24
static GXRgb sFruit[FRUIT_SIZE][FRUIT_SIZE];
static int sFruitTag;

static BOOL LoadFruit(int tag)
{
    if (sFruitTag == tag) {
        return TRUE;
    }
    if (tag < 1 || tag > NUM_BERRIES) {
        return FALSE;
    }
    int item = FIRST_BERRY_IDX + tag - 1;
    void *image = Item_Load(item, ITEM_FILE_TYPE_ICON, HEAP_ID_FIELD1);
    void *palette = Item_Load(item, ITEM_FILE_TYPE_PALETTE, HEAP_ID_FIELD1);
    NNSG2dCharacterData *characters;
    NNSG2dPaletteData *colors;
    if (image && palette && NNS_G2dGetUnpackedCharacterData(image, &characters) && NNS_G2dGetUnpackedPaletteData(palette, &colors)
        && characters->szByte >= 512 && colors->szByte >= 32) {
        const u8 *tiles = characters->pRawData;
        const u16 *rgb = colors->pRawData;
        for (int y = 0; y < FRUIT_SIZE; y++) {
            for (int x = 0; x < FRUIT_SIZE; x++) {
                int tile = (y / 8) * 4 + x / 8;
                int index = (tiles[tile * 32 + y % 8 * 4 + x % 8 / 2] >> (x % 2 * 4)) & 15;
                sFruit[y][x] = index ? rgb[index] & 0x7fff : 0xffff;
            }
        }
        sFruitTag = tag;
    }
    if (palette) {
        Heap_Free(palette);
    }
    if (image) {
        Heap_Free(image);
    }
    return sFruitTag == tag;
}

static void DrawBerry(const Vec3 *origin, Vec3 position, float scale)
{
    const MtxFx43 *camera = NNS_G3dGlbGetCameraMtx();
    float size = scale / FX32_ONE;
    TumblePose pose = {
        .position = position,
        .across = { camera->_00 * size, camera->_10 * size, camera->_20 * size },
        .along = { -camera->_01 * size, -camera->_11 * size, -camera->_21 * size },
        .opacity = 1,
    };
    static const TumbleShape shape = { .width = FRUIT_SIZE, .height = FRUIT_SIZE };
    BeginTumbleTexels(&pose, 48);
    for (int y = 0; y < FRUIT_SIZE; y++) {
        for (int x = 0; x < FRUIT_SIZE; x++) {
            if (sFruit[y][x] != 0xffff) {
                G3_Color(sFruit[y][x]);
                DrawTumbleTexel(&pose, &shape, origin, x, y);
            }
        }
    }
    G3_End();
}

#define CARRIED_BERRY_SCALE 0.38f

// Lift the Berry up the actor's billboard, then towards the eye along the
// same sightline. A fixed depth offset makes it drift at the edge of the view.
static Vec3 HeldBerry(FieldSystem *field, Vec3 pos, float dx, float height)
{
    const MtxFx43 *camera = NNS_G3dGlbGetCameraMtx();
    pos.x += 6 * dx + camera->_01 * height / FX32_ONE;
    pos.y += camera->_11 * height / FX32_ONE;
    pos.z += camera->_21 * height / FX32_ONE;
    if (field->camera->projection == CAMERA_PROJECTION_PERSPECTIVE) {
        VecFx32 eye = Camera_GetPosition(field->camera);
        float pull = 24 / fmaxf(48, Camera_GetDistance(field->camera) / (float)FX32_ONE);
        pos.x += (eye.x / (float)FX32_ONE - pos.x) * pull;
        pos.y += (eye.y / (float)FX32_ONE - pos.y) * pull;
        pos.z += (eye.z / (float)FX32_ONE - pos.z) * pull;
    } else {
        pos.x += camera->_02 * 24.0f / FX32_ONE;
        pos.y += camera->_12 * 24.0f / FX32_ONE;
        pos.z += camera->_22 * 24.0f / FX32_ONE;
    }
    return pos;
}

static Vec3 CarriedBerry(FieldSystem *field, Vec3 pos, int facing)
{
    // Keep the fruit clear of the face and visible beside a turned head.
    if (facing == DIR_NORTH) {
        return HeldBerry(field, pos, 0.8f, 13);
    }
    return HeldBerry(field, pos, MapObject_GetDxFromDir(facing), facing == DIR_SOUTH ? 4.5f : 7);
}

static void DrawFruit(FieldSystem *field, const Vec3 *origin, Vec3 root, float dx, float dz, float age, const WildForage *visit)
{
    float u = fminf(1, age / 0.55f);
    float bounce = fminf(1, fmaxf(0, (age - 0.55f) / 0.25f));
    // Let the berry fall to one side of the plant, then roll back to the visitor.
    float arc = sinf(TAU * 0.5f * age / 1.12f);
    Vec3 position = {
        root.x + 10 * dx * u + 9 * dz * arc,
        root.y + 20 - 16 * u * u + 2.5f * sinf(TAU * 0.5f * bounce),
        root.z + 10 * dz * u + 8 * fabsf(dx) * arc,
    };
    const MtxFx43 *camera = NNS_G3dGlbGetCameraMtx();
    position.x += camera->_02 * 16.0f / FX32_ONE;
    position.y += camera->_12 * 16.0f / FX32_ONE;
    position.z += camera->_22 * 16.0f / FX32_ONE;
    float pickup = Smooth(0.9f, 1.12f, age);
    float size = (1 - pickup) * 0.42f;
    if (visit->forYoung && pickup > 0) {
        Vec3 held = CarriedBerry(field, (Vec3) { root.x + 16 * dx, root.y, root.z + 16 * dz }, visit->facing);
        position.x += (held.x - position.x) * pickup;
        position.y += (held.y - position.y) * pickup;
        position.z += (held.z - position.z) * pickup;
        size += CARRIED_BERRY_SCALE * pickup;
    }
    DrawBerry(origin, position, size);
}

int FieldLeaves_DrawForage(FieldSystem *field, const WildForage *visit)
{
    float age = (visit->age - WILD_FORAGE_IMPACT) / 60.0f;
    Vec3 root = { visit->x * 16 + 8, visit->ground / (float)FX32_ONE, visit->z * 16 + 8 };
    if (age < 0 || age > 1.9f || !PointVisible(field, root)) {
        return 0;
    }
    float dx = -MapObject_GetDxFromDir(visit->facing), dz = -MapObject_GetDzFromDir(visit->facing);
    BOOL fruit = visit->berry && age < 1.12f && LoadFruit(visit->berry);
    int leaves = LoadShapes() ? (visit->berry ? 3 : 7) : 0;
    int drawn = 0;
    Vec3 origin = BeginWorldParticles(field);
    if (fruit) {
        DrawFruit(field, &origin, root, dx, dz, age, visit);
    }
    for (int i = 0; i < leaves; i++) {
        u32 seed = visit->x * 1237 + visit->z * 37 + i * 127;
        float u = (age - 0.04f * i) / (1.1f + 0.5f * Random(seed, 1));
        if (u < 0 || u >= 1) {
            continue;
        }
        float turn = TAU * (Random(seed, 2) + u);
        float drift = 5 + (14 + 10 * Random(seed, 3)) * u;
        float side = (i - (leaves - 1) * 0.5f) * (3 + 4 * u) + 4 * sinf(turn);
        float height = (visit->berry ? 17 : 32) * (1 - u) + 5 * sinf(TAU * u * 0.5f);
        TumblePose pose = {
            .position = { root.x + dx * drift + dz * side, root.y + height, root.z + dz * drift - dx * side },
            .opacity = 1 - Smooth(0.7f, 1, u),
        };
        OrientTumble(&pose, turn, 0.8f * sinf(turn), turn * 2);
        DrawLeaf(&pose, &origin, seed, 50 + i);
        drawn++;
    }
    EndWorldParticles();
    return drawn + fruit;
}

int FieldLeaves_DrawPlay(FieldSystem *field, const WildPlay *play)
{
    BOOL splash = play->kind == WILD_PLAY_PUDDLE;
    BOOL tree = play->kind == WILD_PLAY_CLIMB;
    Vec3 root = { play->x * 16 + 8, play->ground / (float)FX32_ONE, play->z * 16 + 8 };
    float t = (play->age - play->impact) / (tree ? 94.0f : 30.0f);
    if (t >= 1 || !PointVisible(field, root) || (!splash && !LoadShapes())) {
        return 0;
    }
    Vec3 origin = BeginWorldParticles(field);
    if (splash) {
        SIM_SetFieldEffect(0, 0);
        G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, 49, 31, GX_POLYGON_ATTR_MISC_FOG);
        G3_Begin(GX_BEGIN_QUADS);
    }
    int count = splash ? 12 : 5;
    for (int i = 0; i < count; i++) {
        u32 seed = play->x * 1237 + play->z * 37 + i * 127 + play->impact;
        float turn = TAU * (i + Random(seed, 1)) / count;
        float radius = 4 + t * (10 + 7 * Random(seed, 2));
        float arc = 4 * t * (1 - t);
        Vec3 pos = {
            root.x + cosf(turn) * radius,
            root.y + (tree ? 33 * (1 - t) : 1) + arc * (6 + 9 * Random(seed, 3)),
            root.z + 5 + sinf(turn) * radius * 0.6f,
        };
        if (splash) {
            float size = (0.65f + 0.5f * Random(seed, 4)) * (1 - t * t);
            G3_Color(i % 3 ? GX_RGB(9, 23, 31) : GX_RGB(24, 31, 31));
            WorldQuad(&origin, pos, (Vec3) { size, 0, 0 }, (Vec3) { 0, size, -size });
        } else {
            TumblePose pose = { .position = pos, .opacity = 1 - Smooth(0.7f, 1, t) };
            OrientTumble(&pose, turn + TAU * t, 0.8f * sinf(turn), turn + 2 * TAU * t);
            DrawLeaf(&pose, &origin, seed, 50 + i);
        }
    }
    if (splash) {
        G3_End();
    }
    EndWorldParticles();
    return count;
}

// Loose stems, the woven base, then the lined rim. Draw each run of colour
// as a single quad so the little nest needs no texture or sprite allocation.
static const char sNestLayers[WILD_NEST_LAYERS][12][19] = {
    {
        "",
        "",
        "             4",
        "   54      432",
        "    243  432    4",
        "  43425432234432",
        "    224453222",
        "   45322344432",
        "  32  432   23",
        "     32",
    },
    {
        "",
        "            4",
        "    4354454434",
        "   432332223243",
        "  43212222221343",
        " 2432223333222343",
        "  43433222333432",
        "  32544433445223",
        "   232334432232",
        "     21233212",
        "       1111",
    },
    {
        "  6        443",
        "  7653445543345",
        "   4533222334543",
        "  543221111223443",
        " 3432133344321342",
        " 4323445544543243",
        " 3445534433455432",
        "  234345545433276",
        "  43442233444532",
        "   223454432232",
        "     22233322",
        "       1111",
    }
};

static void DrawPixelRows(const Vec3 *origin, Vec3 root, const char rows[][19], int height, const GXRgb colors[], float rise, float depth)
{
    for (int i = 0; i < height; i++) {
        const char *row = rows[i];
        for (int x = 0; row[x];) {
            int end = x + 1;
            while (row[end] == row[x]) {
                end++;
            }
            if (row[x] != ' ') {
                float v = i + 0.5f - height * 0.5f;
                Vec3 middle = { root.x + (x + end - 18) * 0.425f, root.y - v * rise, root.z + v * depth };
                G3_Color(colors[row[x] - '1']);
                WorldQuad(origin, middle, (Vec3) { (end - x) * 0.425f, 0, 0 }, (Vec3) { 0, -rise * 0.5f, depth * 0.5f });
            }
            x = end;
        }
    }
}

static void DrawMeal(FieldSystem *field, const Vec3 *origin, const OverworldNest *site)
{
    float dx = MapObject_GetDxFromDir(site->facing);
    Vec3 parent = { site->builder.x / (float)FX32_ONE, site->builder.y / (float)FX32_ONE, site->builder.z / (float)FX32_ONE };
    Vec3 fruit = CarriedBerry(field, parent, site->facing);
    float t = Smooth(0, 0.8f, site->handoff);
    if (t > 0) {
        Vec3 young = { site->recipient.x / (float)FX32_ONE, site->recipient.y / (float)FX32_ONE, site->recipient.z / (float)FX32_ONE };
        Vec3 end = HeldBerry(field, young, -0.5f * dx, 4);
        fruit.x += (end.x - fruit.x) * t;
        fruit.z += (end.z - fruit.z) * t;
        fruit.y += (end.y - fruit.y) * t + 5 * sinf(TAU * 0.5f * t);
    }
    if (PointVisible(field, fruit) && LoadFruit(site->nest.berry)) {
        DrawBerry(origin, fruit, CARRIED_BERRY_SCALE * (1 - Smooth(0.65f, 1, site->handoff)));
    }
}

int FieldLeaves_DrawNests(FieldSystem *field)
{
    OverworldNest sites[WILD_NEST_LIMIT];
    int count = OverworldEncounters_GetNests(field, sites, NELEMS(sites));
    if (!count) {
        return 0;
    }
    Vec3 origin = BeginWorldParticles(field);
    Vec3 light = AreaLight(field);
    SIM_SetFieldEffect(0, 0);
    G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, 49, 31, GX_POLYGON_ATTR_MISC_FOG);
    G3_Begin(GX_BEGIN_QUADS);
    for (int i = 0; i < count; i++) {
        const WildNest *nest = &sites[i].nest;
        BOOL grass = nest->material == WILD_NEST_GRASS;
        GXRgb colors[] = {
            GX_RGB(7, 5, 4),
            GX_RGB(13, 8, 4),
            grass ? GX_RGB(15, 15, 5) : GX_RGB(19, 12, 6),
            grass ? GX_RGB(22, 23, 8) : GX_RGB(26, 18, 9),
            GX_RGB(31, 26, 15),
            GX_RGB(6, 12, 4),
            GX_RGB(18, 25, 6),
        };
        for (int c = 0; c < NELEMS(colors); c++) {
            colors[c] = GX_RGB(Shade((colors[c] & 31) * light.x), Shade(((colors[c] >> 5) & 31) * light.y), Shade(((colors[c] >> 10) & 31) * light.z));
        }
        Vec3 root = { nest->x * 16 + 8, nest->ground / (float)FX32_ONE + 2.4f, nest->z * 16 + 9 };
        if (nest->layers && PointVisible(field, root)) {
            DrawPixelRows(&origin, root, sNestLayers[nest->layers - 1], 12, colors, 0.32f, 0.85f);
        }
        if (nest->phase == WILD_NEST_CARRY || nest->phase == WILD_NEST_WEAVE) {
            static const char bundle[][19] = { "     76     43", "      6434432", "    543222", "     2    32" };
            VecFx32 pos = sites[i].builder;
            float dx = MapObject_GetDxFromDir(sites[i].facing);
            float height = nest->phase == WILD_NEST_CARRY ? 26 : 21;
            Vec3 sprig = { pos.x / (float)FX32_ONE + 8 * dx, pos.y / (float)FX32_ONE + height, pos.z / (float)FX32_ONE + 8 };
            if (PointVisible(field, sprig)) {
                DrawPixelRows(&origin, sprig, bundle, NELEMS(bundle), colors, 0.8f, 0.3f);
            }
        }
    }
    G3_End();
    for (int i = 0; i < count; i++) {
        if (sites[i].nest.berry) {
            DrawMeal(field, &origin, &sites[i]);
        }
    }
    EndWorldParticles();
    return count;
}

static void DrawParcel(FieldSystem *field, const Vec3 *origin, Vec3 root, const OverworldAccent *accent)
{
    static const char rows[][19] = {
        "      44  44",
        "      454454",
        "    1111441111",
        "    1333553331",
        "    1222442221",
        "     13344331",
        "     13344331",
        "     12244221",
        "     11111111",
    };
    static const GXRgb colors[] = {
        GX_RGB(9, 3, 5), GX_RGB(20, 3, 5), GX_RGB(31, 6, 8), GX_RGB(30, 20, 5), GX_RGB(31, 30, 19)
    };
    float t = accent->progress;
    float fall = fminf(1, t * 3);
    float bounce = fminf(1, fmaxf(0, (t - 1.0f / 3) * 7));
    float side = accent->facing == DIR_EAST ? -1 : 1;
    float height = 13 - 9 * fall * fall + 3 * sinf(TAU * fall / 2) + 2 * sinf(TAU * bounce / 2) - 9 * Smooth(0.82f, 1, t);
    Vec3 pos = HeldBerry(field, root, side * (0.6f + 1.3f * fall), height);
    DrawPixelRows(origin, pos, rows, NELEMS(rows), colors, 0.8f, 0.32f);
}

// Lift both hands to the temples as the head dips and rocks.
static void DrawHands(FieldSystem *field, const Vec3 *origin, Vec3 root, float t)
{
    static const char rows[][19] = {
        " 11            11",
        "1331          1331",
        "1321          1231",
        " 1321        1231",
        "  121        121",
        "   1          1",
    };
    Vec3 light = AreaLight(field);
    GXRgb colors[] = {
        GX_RGB(3, 3, 3),
        GX_RGB(Shade(22 * light.x), Shade(14 * light.y), Shade(5 * light.z)),
        GX_RGB(Shade(30 * light.x), Shade(24 * light.y), Shade(10 * light.z)),
    };
    float lift = Smooth(0, 0.18f, t) - Smooth(0.82f, 1, t);
    float arc = sinf(TAU * t * 0.5f);
    Vec3 hands = HeldBerry(field, root, -0.21f * arc * sinf(3 * TAU * t), (7 + 7.5f * lift) * (1 - 0.16f * arc));
    DrawPixelRows(origin, hands, rows, NELEMS(rows), colors, 0.85f, 0.45f);
}

static void DrawMotes(const Vec3 *origin, Vec3 root, const OverworldAccent *accent)
{
    float t = accent->progress;
    BOOL snow = accent->kind == WILD_ACCENT_SNOW;
    BOOL glow = accent->kind == WILD_ACCENT_GLOW;
    int count = snow ? 10 : glow ? 1 : 5;
    for (int i = 0; i < count; i++) {
        float a = TAU * (i / (float)count + (snow ? 0 : t * 0.4f));
        float r = snow ? 3 + t * 10 : 10;
        Vec3 pos = { root.x + r * cosf(a), root.y, root.z + 7 };
        float size = 1 - t;
        if (snow) {
            pos.y += 1 + (20 + 6 * (i % 3)) * t * (1 - t);
            pos.z += r * sinf(a) / 2;
            G3_Color(i % 2 ? GX_RGB(21, 27, 31) : GX_RGB(31, 31, 31));
        } else {
            pos.y += glow ? 10 : 14 + r * sinf(a);
            size = sinf(TAU * t / 2) * fabsf(sinf(TAU * t * (glow ? 1.5f : 2) + i)) * (glow ? 2 : 1);
            G3_Color(accent->kind == WILD_ACCENT_STAR ? GX_RGB(31, 23, 31) : GX_RGB(31, 29, 9));
            WorldQuad(origin, pos, (Vec3) { 0.5f * size, 0, 0 }, (Vec3) { 0, 2 * size, -size });
        }
        WorldQuad(origin, pos, (Vec3) { size * (snow ? 1 : 2), 0, 0 }, (Vec3) { 0, 0.6f * size, -0.5f * size });
    }
}

int FieldLeaves_DrawAccents(FieldSystem *field)
{
    OverworldAccent accents[OVERWORLD_ENCOUNTER_CAPACITY];
    int count = OverworldEncounters_GetAccents(field, accents, NELEMS(accents));
    if (!count) {
        return 0;
    }
    Vec3 origin = BeginWorldParticles(field);
    SIM_SetFieldEffect(0, 0);
    G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, 49, 31, GX_POLYGON_ATTR_MISC_FOG);
    G3_Begin(GX_BEGIN_QUADS);
    for (int i = 0; i < count; i++) {
        VecFx32 pos = accents[i].pos;
        Vec3 root = { pos.x / (float)FX32_ONE, pos.y / (float)FX32_ONE, pos.z / (float)FX32_ONE };
        if (PointVisible(field, root)) {
            if (accents[i].kind == WILD_ACCENT_PARCEL) {
                DrawParcel(field, &origin, root, &accents[i]);
            } else if (accents[i].kind == WILD_ACCENT_HANDS) {
                DrawHands(field, &origin, root, accents[i].progress);
            } else {
                DrawMotes(&origin, root, &accents[i]);
            }
        }
    }
    G3_End();
    EndWorldParticles();
    return count;
}
