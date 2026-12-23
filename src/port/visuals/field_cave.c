#include "port/visuals/field_cave.h"

#include "field_world_particles.h"
#include "map_header.h"
#include "map_header_data.h"

#define DRIP_LIMIT   72
#define DROPLETS     7
#define FALL_HEIGHT  112
#define FALL_SECONDS 0.60f
#define FALL_GRAVITY (2 * FALL_HEIGHT / (FALL_SECONDS * FALL_SECONDS))
// How long the rings of a drop on water stay visible.
#define RING_SECONDS 2.2f

typedef struct {
    Vec3 position; // Where the drops land, on whole pixels.
    u32 seed;
    float age; // Seconds since a drop landed; the next one falls below 0.
    BOOL wet, puddle;
} Drip;

enum ExitSide {
    EXIT_NORTH,
    EXIT_EAST,
    EXIT_SOUTH,
    EXIT_WEST,
};

#define EXIT_LIMIT  8
#define EXIT_LENGTH 72
#define EXIT_HEIGHT 24
#define HAZE_HEIGHT 16
#define EXIT_NEAR   11 // Half the width of an opening one tile wide.
#define EXIT_SPREAD 15
#define EXIT_MOTES  54
#define MOTE_LIMIT  (2 * EXIT_MOTES) // For openings several tiles wide.

// One opening to the outside, of one or more tiles next to each other.
typedef struct {
    enum ExitSide side;
    int lowX, lowZ, highX, highZ;
} Exit;

// Where its light falls: along inwards from the wall, across to the side.
typedef struct {
    Vec3 start, along, across;
    float length;
    int tiles; // The opening's width.
} Beam;

typedef struct {
    Vec3 right, up;
} Facing;

static Vec3 Add(Vec3 a, Vec3 b, float scale)
{
    return (Vec3) { a.x + b.x * scale, a.y + b.y * scale, a.z + b.z * scale };
}

static Vec3 Scale(Vec3 v, float scale)
{
    return (Vec3) { v.x * scale, v.y * scale, v.z * scale };
}

static BOOL WaterTile(FieldSystem *field, int x, int z)
{
    u8 behavior = TileBehavior(field, x, z);
    return behavior != 255 && !TileBehavior_IsBridgeOverWater(behavior) && !TileBehavior_IsWaterfall(behavior)
        && (TileBehavior_IsSurfable(behavior) || TileBehavior_IsPuddle(behavior) || TileBehavior_IsShallowWater(behavior));
}

typedef struct {
    float left, top, right, bottom;
} WaterArea;

// The part of a tile of water that its bank leaves free, in world units. The
// shallow lakes in the Lake Guardians' caverns share their outer tiles with it.
static WaterArea TileWater(FieldSystem *field, int x, int z)
{
    float bank = TileBehavior_IsSurfable(TileBehavior(field, x, z)) ? 0 : 6;
    return (WaterArea) {
        x * 16 + (WaterTile(field, x - 1, z) ? 0 : bank),
        z * 16 + (WaterTile(field, x, z - 1) ? 0 : bank),
        x * 16 + 16 - (WaterTile(field, x + 1, z) ? 0 : bank),
        z * 16 + 16 - (WaterTile(field, x, z + 1) ? 0 : bank),
    };
}

static BOOL FloorTile(FieldSystem *field, int x, int z)
{
    u8 behavior = TileBehavior(field, x, z);
    return behavior != 255 && TileBehavior_IsCaveFloor(behavior) && !TerrainCollisionManager_CheckCollision(field, x, z);
}

static BOOL LevelGround(FieldSystem *field, float x, float z, float height)
{
    float ground;
    return GroundHeight(field, x, z, height, &ground) && fabsf(ground - height) < 0.5f;
}

// Some parts of a cave are damp and others dry.
static float Dampness(int x, int z)
{
    float u = x / 9.0f, v = z / 9.0f;
    int cellX = (int)floorf(u), cellZ = (int)floorf(v);
    u = Smooth(0, 1, u - cellX);
    v = Smooth(0, 1, v - cellZ);
    u32 seed = (u32)cellX * 7919 + cellZ;
    float top = Random(seed, 1) * (1 - u) + Random(seed + 7919, 1) * u;
    float bottom = Random(seed + 1, 1) * (1 - u) + Random(seed + 7920, 1) * u;
    return top * (1 - v) + bottom * v;
}

static BOOL TileDrip(FieldSystem *field, int x, int z, float time, float hint, Drip *drip)
{
    u32 seed = (u32)x * 0x3c6ef372u ^ (u32)z * 0x5851f42du;
    float chance = Random(seed, 1);
    if (chance >= 0.02f + 0.13f * Dampness(x, z)) {
        return FALSE;
    }
    drip->wet = WaterTile(field, x, z);
    if (!drip->wet && !FloorTile(field, x, z)) {
        return FALSE;
    }
    drip->seed = seed;
    drip->position.x = x * 16 + 5 + (int)(7 * Random(seed, 2));
    drip->position.z = z * 16 + 5 + (int)(7 * Random(seed, 3));
    if (drip->wet) {
        WaterArea water = TileWater(field, x, z);
        if (water.right - water.left < 16 && water.bottom - water.top < 16) {
            return FALSE; // Banks are round at their corners.
        }
        drip->position.x = fminf(fmaxf(drip->position.x, water.left + 2), water.right - 2);
        drip->position.z = fminf(fmaxf(drip->position.z, water.top + 2), water.bottom - 2);
    }
    if (!GroundHeight(field, drip->position.x, drip->position.z, hint, &drip->position.y)) {
        return FALSE;
    }
    // A few drip steadily, most only now and then.
    float period = 1.5f + 6.5f * Random(seed, 4) * Random(seed, 5);
    float cycle = time / period + Random(seed, 6);
    drip->age = (cycle - floorf(cycle)) * period;
    if (drip->age > period - FALL_SECONDS) {
        drip->age -= period;
    }
    // Water gathers where the stone around is level.
    drip->puddle = FALSE;
    if (!drip->wet && Random(seed, 7) < 0.45f) {
        drip->puddle = TRUE;
        for (int i = 0; i < 4 && drip->puddle; i++) {
            float cornerX = drip->position.x + (i & 1 ? 9 : -9), cornerZ = drip->position.z + (i & 2 ? 9 : -9);
            drip->puddle = FloorTile(field, (int)floorf(cornerX / 16), (int)floorf(cornerZ / 16))
                && LevelGround(field, cornerX, cornerZ, drip->position.y);
        }
    }
    return TRUE;
}

static void SetMaterial(int alpha, int id)
{
    G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, id, alpha, GX_POLYGON_ATTR_MISC_FOG);
}

static void GroundQuad(const Vec3 *origin, const Vec3 *center, float left, float top, float right, float bottom, float reach)
{
    const float corners[4][2] = { { left, top }, { right, top }, { right, bottom }, { left, bottom } };
    for (int i = 0; i < 4; i++) {
        G3_TexCoord((fx32)((corners[i][0] / reach + 1) * 4 * FX32_ONE), (fx32)((corners[i][1] / reach + 1) * 4 * FX32_ONE));
        WorldVertex(origin, center->x + corners[i][0], center->y + 0.25f, center->z + corners[i][1]);
    }
}

// Rings spread over the tiles of water around the drop, but not onto the bank.
static void DrawRings(FieldSystem *field, const Vec3 *origin, const Drip *drip)
{
    const float reach = SIM_DRIP_REACH;
    const Vec3 *p = &drip->position;
    SIM_SetFieldEffect(40, drip->age);
    SetMaterial(30, 50);
    G3_Color(GX_RGB(25, 30, 31));
    G3_Begin(GX_BEGIN_QUADS);
    int firstX = (int)floorf((p->x - reach) / 16), firstZ = (int)floorf((p->z - reach) / 16);
    for (int z = firstZ; z * 16 < p->z + reach; z++) {
        for (int x = firstX; x * 16 < p->x + reach; x++) {
            if (!WaterTile(field, x, z)) {
                continue;
            }
            WaterArea water = TileWater(field, x, z);
            float left = fmaxf(water.left - p->x, -reach), right = fminf(water.right - p->x, reach);
            float top = fmaxf(water.top - p->z, -reach), bottom = fminf(water.bottom - p->z, reach);
            if (left < right && top < bottom) {
                GroundQuad(origin, p, left, top, right, bottom, reach);
            }
        }
    }
    G3_End();
}

static void DrawPuddle(const Vec3 *origin, const Drip *drip)
{
    const float reach = SIM_DRIP_PUDDLE;
    SIM_SetFieldEffect(41, drip->age < 0 ? 9 : drip->age);
    SetMaterial(30, 50);
    G3_Color(GX_RGB(22, 27, 31));
    G3_Begin(GX_BEGIN_QUADS);
    GroundQuad(origin, &drip->position, -reach, -reach, reach, reach, reach);
    G3_End();
}

// A solid pixel, or part of one: drops stay as crisp as the sprites.
static void Pixel(const Vec3 *origin, const Facing *facing, Vec3 center, float width, float height)
{
    WorldQuad(origin, center, Scale(facing->right, width), Scale(facing->up, height));
}

static void DrawFall(const Vec3 *origin, const Facing *facing, const Drip *drip)
{
    float fallen = FALL_SECONDS + drip->age;
    float height = FALL_HEIGHT - 0.5f * FALL_GRAVITY * fallen * fallen;
    // It comes out of the dark below the ceiling, stretched by its speed.
    float light = Smooth(0.10f, 0.55f, fallen / FALL_SECONDS);
    float length = fminf(2 + FALL_GRAVITY * fallen * 0.028f, height + 2);
    if (light < 0.03f) {
        return;
    }
    Vec3 head = drip->position;
    head.y += height + 1;
    Vec3 tail = head;
    tail.y += length * 0.5f;
    SIM_SetFieldEffect(37, light);
    SetMaterial(30, 50);
    G3_Color(GX_RGB(22, 28, 31));
    G3_Begin(GX_BEGIN_QUADS);
    // Upside down: the effect's bright end is where t is 1.
    WorldQuad(origin, tail, Scale(facing->right, 0.95f), (Vec3) { 0, -length * 0.5f, 0 });
    G3_End();

    SIM_SetFieldEffect(0, 0);
    SetMaterial(1 + (int)(29 * light), 51);
    G3_Begin(GX_BEGIN_QUADS);
    G3_Color(GX_RGB(24, 29, 31));
    Pixel(origin, facing, head, 0.5f, 0.95f);
    G3_End();
}

static void DrawSplash(const Vec3 *origin, const Facing *facing, const Drip *drip)
{
    const Vec3 *p = &drip->position;
    float age = drip->age;
    u32 seed = drip->seed;
    SIM_SetFieldEffect(0, 0);
    SetMaterial(31, 0);
    G3_Begin(GX_BEGIN_QUADS);
    // Stone throws the drop apart; water mostly swallows it.
    int count = drip->wet ? 4 : DROPLETS;
    for (int i = 0; i < count; i++) {
        float angle = TAU * (i + 0.7f * Random(seed + i, 1)) / count;
        float out = (drip->wet ? 9 : 15) * (0.6f + 0.8f * Random(seed + i, 2));
        float rise = (drip->wet ? 34 : 40) * (0.6f + 0.6f * Random(seed + i, 3));
        float height = 0.6f + rise * age - 0.5f * 230 * age * age;
        if (height < 0) {
            continue;
        }
        float size = (0.36f + 0.20f * Random(seed + i, 4)) * (1 - Smooth(0.15f, 0.5f, age));
        Vec3 droplet = { p->x + cosf(angle) * out * age, p->y + height, p->z + sinf(angle) * out * age };
        G3_Color(i & 1 ? GX_RGB(23, 28, 30) : GX_RGB(15, 20, 24));
        Pixel(origin, facing, droplet, size, size);
    }
    if (drip->wet && age < 0.46f) {
        // The water closes and throws up a bead, which falls back in.
        float height = 52 * age - 0.5f * 226 * age * age;
        Vec3 bead = { p->x, p->y + 0.6f + height, p->z };
        Vec3 neck = { p->x, p->y + 0.3f + height * 0.4f, p->z };
        G3_Color(GX_RGB(15, 23, 28));
        Pixel(origin, facing, neck, 0.32f, height * 0.4f * (1 - Smooth(0.16f, 0.30f, age)));
        G3_Color(GX_RGB(24, 30, 31));
        Pixel(origin, facing, bead, 0.62f, 0.78f);
        G3_Color(GX_RGB(31, 31, 31));
        Pixel(origin, facing, Add(Add(bead, facing->right, -0.2f), facing->up, 0.3f), 0.28f, 0.28f);
    }
    G3_End();
}

static int DrawDrips(FieldSystem *field, const Vec3 *origin, const Facing *facing, float time)
{
    static Drip drips[DRIP_LIMIT];
    int count = 0, drawn = 0;
    int tileX = (int)floorf(origin->x / 16), tileZ = (int)floorf(origin->z / 16), side = ViewSideTiles(field);
    for (int z = tileZ - 14; z <= tileZ + 12; z++) {
        for (int x = tileX - side; x <= tileX + side && count < DRIP_LIMIT; x++) {
            Drip *drip = &drips[count];
            if (!TileDrip(field, x, z, time, origin->y, drip)) {
                continue;
            }
            Vec3 top = drip->position;
            top.y += FALL_HEIGHT * 0.5f;
            if (PointVisible(field, drip->position) || PointVisible(field, top)) {
                count++;
            }
        }
    }
    for (int i = 0; i < count; i++) {
        const Drip *drip = &drips[i];
        if (drip->puddle) {
            DrawPuddle(origin, drip);
        } else if (drip->wet && drip->age >= 0 && drip->age < RING_SECONDS) {
            DrawRings(field, origin, drip);
        }
    }
    for (int i = 0; i < count; i++) {
        const Drip *drip = &drips[i];
        if (drip->age < 0) {
            DrawFall(origin, facing, drip);
            drawn++;
        } else if (drip->age < 0.5f) {
            DrawSplash(origin, facing, drip);
            drawn++;
        }
    }
    return drawn;
}

static int FindExits(FieldSystem *field, Exit exits[EXIT_LIMIT])
{
    int count = 0;
    const WarpEvent *warp;
    for (int i = 0; (warp = MapHeaderData_GetWarpEventByIndex(field, i)) != NULL; i++) {
        if (warp->destHeaderID >= MAP_HEADER_COUNT || !MapHeader_IsOutdoors(warp->destHeaderID)) {
            continue;
        }
        u8 behavior = TileBehavior(field, warp->x, warp->z);
        enum ExitSide side;
        if (TileBehavior_IsWarpNorth(behavior) || TileBehavior_IsWarpEntranceNorth(behavior)) {
            side = EXIT_NORTH;
        } else if (TileBehavior_IsWarpEast(behavior) || TileBehavior_IsWarpEntranceEast(behavior)) {
            side = EXIT_EAST;
        } else if (TileBehavior_IsWarpSouth(behavior) || TileBehavior_IsWarpEntranceSouth(behavior)) {
            side = EXIT_SOUTH;
        } else if (TileBehavior_IsWarpWest(behavior) || TileBehavior_IsWarpEntranceWest(behavior)) {
            side = EXIT_WEST;
        } else {
            continue; // Not loaded, or not a way through the wall.
        }
        // Wide openings have a warp on every tile.
        BOOL merged = FALSE;
        for (int j = 0; j < count && !merged; j++) {
            Exit *exit = &exits[j];
            if (exit->side == side && warp->x >= exit->lowX - 1 && warp->x <= exit->highX + 1 && warp->z >= exit->lowZ - 1 && warp->z <= exit->highZ + 1) {
                exit->lowX = min(exit->lowX, warp->x);
                exit->highX = max(exit->highX, warp->x);
                exit->lowZ = min(exit->lowZ, warp->z);
                exit->highZ = max(exit->highZ, warp->z);
                merged = TRUE;
            }
        }
        if (!merged && count < EXIT_LIMIT) {
            exits[count++] = (Exit) { side, warp->x, warp->z, warp->x, warp->z };
        }
    }
    return count;
}

static BOOL ExitBeam(FieldSystem *field, const Exit *exit, float hint, Beam *beam)
{
    static const signed char inwards[][2] = {
        [EXIT_NORTH] = { 0, 1 },
        [EXIT_EAST] = { -1, 0 },
        [EXIT_SOUTH] = { 0, -1 },
        [EXIT_WEST] = { 1, 0 },
    };
    float x = inwards[exit->side][0], z = inwards[exit->side][1];
    beam->along = (Vec3) { x, 0, z };
    beam->across = (Vec3) { z, 0, x };
    // From the wall at the outer edge of the warp's tile.
    beam->start = (Vec3) { (exit->lowX + exit->highX + 1) * 8 - x * 8, 0, (exit->lowZ + exit->highZ + 1) * 8 - z * 8 };
    if (!GroundHeight(field, beam->start.x + x * 8, beam->start.z + z * 8, hint, &beam->start.y)) {
        return FALSE;
    }
    beam->tiles = 1 + (exit->highX - exit->lowX) + (exit->highZ - exit->lowZ);
    // The light stays on the level ground in front of the opening.
    beam->length = 16;
    while (beam->length < EXIT_LENGTH && LevelGround(field, beam->start.x + x * (beam->length + 8), beam->start.z + z * (beam->length + 8), beam->start.y)) {
        beam->length += 8;
    }
    Vec3 middle = Add(beam->start, beam->along, beam->length * 0.5f), end = Add(beam->start, beam->along, beam->length);
    return PointVisible(field, beam->start) || PointVisible(field, middle) || PointVisible(field, end);
}

static void DrawBeam(const Vec3 *origin, const Beam *beam, float strength, GXRgb color)
{
    // Light on the floor, and the lit haze that falls to it from the opening.
    // Side by side, the light of several tiles adds up to one wide beam.
    if (beam->tiles > 1) {
        strength *= 0.72f;
    }
    for (int layer = 0; layer < 2; layer++) {
        float far = layer == 0 ? beam->length : beam->length * 0.85f;
        SIM_SetFieldEffect(42, strength * (layer == 0 ? 0.62f : 0.42f));
        SetMaterial(30, 45 + layer);
        G3_Color(color);
        G3_Begin(GX_BEGIN_QUADS);
        for (int i = 0; i < 4 * beam->tiles; i++) {
            int point = i % 4;
            BOOL inside = point == 1 || point == 2;
            float side = (point < 2 ? -1 : 1) * (EXIT_NEAR + EXIT_SPREAD) + (i / 4 * 2 + 1 - beam->tiles) * 8;
            Vec3 corner = Add(Add(beam->start, beam->along, inside ? far : 0), beam->across, side);
            corner.y += layer == 1 && !inside ? HAZE_HEIGHT : 0.4f;
            G3_TexCoord(inside ? 8 * FX32_ONE : 0, point < 2 ? 0 : 8 * FX32_ONE);
            WorldVertex(origin, corner.x, corner.y, corner.z);
        }
        G3_End();
    }
}

// Dust hangs in the light and shows only there. It sinks slowly on the draft
// from outside and glints as it turns.
static int DrawDust(FieldSystem *field, const Vec3 *origin, const Facing *facing, const Beam *beam, int index, float time, float strength, GXRgb color)
{
    enum { LEVELS = 5 };
    struct {
        Vec3 position;
        float size;
        int level;
    } motes[MOTE_LIMIT];
    int count = 0, limit = beam->tiles > 1 ? MOTE_LIMIT : EXIT_MOTES;
    for (int i = 0; i < limit; i++) {
        u32 seed = index * 1000 + i;
        float along = Random(seed, 1) + time * (0.022f + 0.030f * Random(seed, 2));
        along -= floorf(along);
        float height = Random(seed, 3) - time * (0.010f + 0.020f * Random(seed, 4));
        height -= floorf(height);
        float across = 2 * Random(seed, 5) - 1;
        // Fades in and out at the edges of the beam, so motes wrap unseen.
        float light = Smooth(0, 0.10f, along) * (1 - Smooth(0.55f, 1, along)) * (1 - Smooth(0.45f, 1, fabsf(across)))
            * Smooth(0, 0.12f, height) * (1 - Smooth(0.80f, 1, height));
        float turn = sinf(time * (0.7f + 1.3f * Random(seed, 6)) + TAU * Random(seed, 7));
        float glint = turn > 0 ? turn * turn * turn : 0;
        light *= strength * (0.42f + 0.58f * glint);
        int level = (int)(light * LEVELS + 0.5f);
        if (level < 1) {
            continue;
        }
        float spread = beam->tiles * 8 + 3 + EXIT_SPREAD * along;
        float slow = 0.25f + 0.30f * Random(seed, 8), phase = TAU * Random(seed, 9);
        Vec3 p = Add(Add(beam->start, beam->along, along * beam->length + 2.5f * sinf(slow * 1.3f * time + phase * 2)),
            beam->across, across * spread + 4 * sinf(slow * time + phase));
        p.y += 1 + height * EXIT_HEIGHT * (1.05f - 0.5f * along) + 1.5f * sinf(slow * 1.7f * time + phase * 3);
        // The air parts around the player.
        float dx = p.x - origin->x, dz = p.z - origin->z;
        float distance = sqrtf(dx * dx + dz * dz);
        float push = 7 * (1 - Smooth(0, 15, distance)) / fmaxf(distance, 1);
        p.x += dx * push;
        p.z += dz * push;
        if (!PointVisible(field, p)) {
            continue;
        }
        motes[count].position = p;
        motes[count].size = 0.28f + 0.24f * Random(seed, 10) + 0.10f * glint;
        motes[count++].level = level > LEVELS ? LEVELS : level;
    }
    SIM_SetFieldEffect(0, 0);
    for (int level = 1; level <= LEVELS; level++) {
        SetMaterial(level * 6, 52 + level);
        G3_Color(color);
        G3_Begin(GX_BEGIN_QUADS);
        for (int i = 0; i < count; i++) {
            if (motes[i].level == level) {
                Pixel(origin, facing, motes[i].position, motes[i].size, motes[i].size);
            }
        }
        G3_End();
    }
    return count;
}

static int DrawExits(FieldSystem *field, const Vec3 *origin, const Facing *facing, float time, float sun)
{
    Exit exits[EXIT_LIMIT];
    int count = FindExits(field, exits), drawn = 0;
    // Warm daylight, cool moonlight.
    GXRgb color = GX_RGB(17 + (int)(14 * sun), 23 + (int)(6 * sun), 31 - (int)(8 * sun));
    GXRgb dust = GX_RGB(24 + (int)(7 * sun), 28 + (int)(3 * sun), 31 - (int)(4 * sun));
    for (int i = 0; i < count; i++) {
        Beam beam;
        if (!ExitBeam(field, &exits[i], origin->y, &beam)) {
            continue;
        }
        DrawBeam(origin, &beam, 0.45f + 0.55f * sun, color);
        drawn += DrawDust(field, origin, facing, &beam, i, time, 0.55f + 0.45f * sun, dust);
    }
    return drawn;
}

int FieldCave_Draw(FieldSystem *field, float time, float sun)
{
    Vec3 origin = BeginWorldParticles(field);
    const MtxFx43 *camera = NNS_G3dGlbGetCameraMtx();
    Facing facing = {
        { camera->_00 / (float)FX32_ONE, camera->_10 / (float)FX32_ONE, camera->_20 / (float)FX32_ONE },
        { camera->_01 / (float)FX32_ONE, camera->_11 / (float)FX32_ONE, camera->_21 / (float)FX32_ONE },
    };
    int drawn = DrawDrips(field, &origin, &facing, time);
    drawn += DrawExits(field, &origin, &facing, time, sun);
    EndWorldParticles();
    return drawn;
}
