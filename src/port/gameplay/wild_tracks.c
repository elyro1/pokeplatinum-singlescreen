#include "port/gameplay/wild_tracks.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "constants/field/map.h"
#include "generated/map_headers.h"
#include "generated/species.h"

#include "field/field_system.h"
#include "overlay005/footprint_type.h"
#include "overlay005/land_data.h"

#include "port/gameplay/nuzlocke.h"
#include "port/gameplay/wild_herds.h"
#include "port/gameplay/wild_randomizer.h"
#include "port/gameplay/world_seed.h"

#include "map_header.h"
#include "map_header_data.h"
#include "map_matrix.h"
#include "map_tile_behavior.h"
#include "math_util.h"
#include "player_avatar.h"
#include "rtc.h"
#include "system_data.h"
#include "terrain_collision_manager.h"

#define CELL          WILD_TRACK_CELL_TILES
#define ZONE_PERCENT  20
#define START_TRIES   12
#define SPECIES_TRIES 4
#define STRIDE        11.0f // World units between two prints
#define TRACK_WIDTH   4.5f // Of either foot from the middle
#define MAX_STEP      8.0f // Steeper than this and it goes around
#define FOUND_LIMIT   32

typedef struct TrackZone {
    u16 map;
    u8 level;
    u16 species[6];
    u8 cells[4][2]; // 32×32 areas with room for a trail, excluding Snorlax's beach
} TrackZone;

// Rare here, and all of them leave a print. Levels are just above the zone's own wild Pokémon.
static const TrackZone sZones[] = {
    { MAP_HEADER_ROUTE_212_SOUTH, 27, { SPECIES_BRELOOM, SPECIES_LICKITUNG, SPECIES_KECLEON, SPECIES_TANGELA, SPECIES_SLOWPOKE },
        { { 16, 26 }, { 17, 26 } } },
    { MAP_HEADER_ROUTE_213, 27, { SPECIES_SANDSLASH, SPECIES_KANGASKHAN, SPECIES_CORPHISH, SPECIES_KRABBY },
        { { 22, 25 }, { 20, 26 }, { 21, 26 } } },
    { MAP_HEADER_ROUTE_216, 36, { SPECIES_ABSOL, SPECIES_URSARING, SPECIES_STANTLER, SPECIES_DELIBIRD, SPECIES_PILOSWINE },
        { { 9, 12 }, { 10, 12 }, { 11, 12 } } },
    { MAP_HEADER_ROUTE_217, 36, { SPECIES_ABSOL, SPECIES_URSARING, SPECIES_STANTLER, SPECIES_DELIBIRD, SPECIES_PILOSWINE },
        { { 9, 8 }, { 9, 9 }, { 9, 10 }, { 9, 11 } } },
    { MAP_HEADER_ACUITY_LAKEFRONT, 36, { SPECIES_ABSOL, SPECIES_URSARING, SPECIES_STANTLER, SPECIES_DELIBIRD, SPECIES_PILOSWINE },
        { { 9, 7 }, { 10, 7 } } },
    { MAP_HEADER_ROUTE_222, 42, { SPECIES_KINGLER, SPECIES_KANGASKHAN, SPECIES_SANDSLASH, SPECIES_DONPHAN, SPECIES_PERSIAN },
        { { 23, 24 }, { 24, 24 } } },
    { MAP_HEADER_ROUTE_224, 53, { SPECIES_KINGLER, SPECIES_KANGASKHAN, SPECIES_SANDSLASH, SPECIES_DONPHAN, SPECIES_PERSIAN },
        { { 28, 16 } } },
    { MAP_HEADER_ROUTE_228, 53, { SPECIES_MAROWAK, SPECIES_SANDSLASH, SPECIES_DONPHAN, SPECIES_KANGASKHAN, SPECIES_GABITE },
        { { 24, 10 }, { 24, 11 }, { 24, 12 } } },
};

static const s8 sSteps[4][2] = { { 0, -1 }, { 0, 1 }, { -1, 0 }, { 1, 0 } };

static WildTrail sTrails[WILD_TRACK_TRAILS];
static u32 sFound[FOUND_LIMIT];
static int sNextFound;

static u32 Mix(u32 hash, u32 value)
{
    hash ^= value + 0x9E3779B9 + (hash << 6) + (hash >> 2);
    hash = (hash ^ (hash >> 16)) * 0x85EBCA6B;
    hash = (hash ^ (hash >> 13)) * 0xC2B2AE35;
    return hash ^ (hash >> 16);
}

static int Roll(u32 key, u32 question, int sides)
{
    return Mix(key, question) % sides;
}

static const TrackZone *FindZone(int map)
{
    for (int i = 0; i < NELEMS(sZones); i++) {
        if (sZones[i].map == map) {
            return &sZones[i];
        }
    }
    return NULL;
}

u32 WildTracks_Key(u32 seed, int map, int cellX, int cellZ, int timeBlock)
{
    // Pick once for the whole zone, independent of which cells the player visits first.
    const TrackZone *zone = FindZone(map);
    u32 key = Mix(Mix(Mix(seed, 'T'), map), timeBlock);
    if (zone == NULL || Roll(key, 'E', 100) >= ZONE_PERCENT) {
        return 0;
    }
    int count = 0;
    while (count < NELEMS(zone->cells) && zone->cells[count][0] != 0) {
        count++;
    }
    if (count == 0) {
        return 0;
    }
    const u8 *cell = zone->cells[Roll(key, 'C', count)];
    if (cell[0] != cellX || cell[1] != cellZ) {
        return 0;
    }
    return key != 0 ? key : 1;
}

u16 WildTracks_Species(u32 key, int map, int attempt)
{
    const TrackZone *zone = FindZone(map);
    int count = 0;
    while (zone != NULL && count < NELEMS(zone->species) && zone->species[count] != SPECIES_NONE) {
        count++;
    }
    return attempt < count ? zone->species[(Roll(key, 'P', count) + attempt) % count] : SPECIES_NONE;
}

int WildTracks_Walk(const float (*points)[2], int count, float stride, float width, WildTrackPrint *prints, int limit)
{
    int printed = 0;
    float next = stride / 2; // Distance to the next print
    for (int i = 0; i + 1 < count; i++) {
        float dx = points[i + 1][0] - points[i][0], dz = points[i + 1][1] - points[i][1];
        float length = sqrtf(dx * dx + dz * dz);
        if (length < 0.001f) {
            continue;
        }
        dx /= length;
        dz /= length;
        for (; next < length && printed < limit; next += stride) {
            float side = printed & 1 ? -width : width;
            prints[printed] = (WildTrackPrint) {
                .x = points[i][0] + dx * next + dz * side,
                .z = points[i][1] + dz * next - dx * side,
                .headingX = dx,
                .headingZ = dz,
                .left = !(printed & 1),
            };
            printed++;
        }
        next -= length;
    }
    return printed;
}

static BOOL CanStep(const WildTrackMap *map, int x, int z, int toX, int toZ)
{
    return toX >= 0 && toZ >= 0 && toX < CELL && toZ < CELL && map->ground[toZ][toX] != WILD_TRACK_NO_GROUND
        && fabsf(map->height[toZ][toX] - map->height[z][x]) <= MAX_STEP;
}

// Every distance from a tile over soft ground. Returns the number of tiles that can be a trail's end.
static int Spread(const WildTrackMap *map, int startX, int startZ, u8 distance[CELL][CELL])
{
    static u16 queue[CELL * CELL];
    int head = 0, tail = 0, ends = 0;
    memset(distance, 0xFF, CELL * CELL);
    distance[startZ][startX] = 0;
    queue[tail++] = startZ * CELL + startX;
    while (head < tail) {
        int x = queue[head] % CELL, z = queue[head] / CELL;
        head++;
        ends += distance[z][x] >= WILD_TRACK_MIN_TILES;
        if (distance[z][x] >= WILD_TRACK_MAX_TILES) {
            continue;
        }
        for (int i = 0; i < 4; i++) {
            int toX = x + sSteps[i][0], toZ = z + sSteps[i][1];
            if (CanStep(map, x, z, toX, toZ) && distance[toZ][toX] == 0xFF) {
                distance[toZ][toX] = distance[z][x] + 1;
                queue[tail++] = toZ * CELL + toX;
            }
        }
    }
    return ends;
}

// Only tiles with soft ground on every side.
static void Shrink(const WildTrackMap *map, WildTrackMap *inner)
{
    *inner = *map;
    for (int i = 0; i < CELL * CELL * 4; i++) {
        int x = i / 4 % CELL + sSteps[i % 4][0], z = i / 4 / CELL + sSteps[i % 4][1];
        if (x >= 0 && z >= 0 && x < CELL && z < CELL && map->ground[z][x] == WILD_TRACK_NO_GROUND) {
            inner->ground[i / 4 / CELL][i / 4 % CELL] = WILD_TRACK_NO_GROUND;
        }
    }
}

static BOOL Lay(u32 key, const WildTrackMap *map, WildTrail *trail)
{
    static u8 distance[CELL][CELL];
    int soft = 0, ends = 0;
    trail->count = 0;
    for (int i = 0; i < CELL * CELL; i++) {
        soft += map->ground[i / CELL][i % CELL] != WILD_TRACK_NO_GROUND;
    }
    for (int attempt = 0; soft >= WILD_TRACK_MIN_TILES && ends == 0 && attempt < START_TRIES; attempt++) {
        int skip = Roll(key, 0x100 + attempt, soft);
        for (int i = 0; i < CELL * CELL; i++) {
            if (map->ground[i / CELL][i % CELL] != WILD_TRACK_NO_GROUND && skip-- == 0) {
                ends = Spread(map, i % CELL, i / CELL, distance);
                break;
            }
        }
    }
    if (ends == 0) {
        return FALSE;
    }
    int skip = Roll(key, 'Z', ends), x = 0, z = 0;
    for (int i = 0; i < CELL * CELL; i++) {
        int steps = distance[i / CELL][i % CELL];
        if (steps != 0xFF && steps >= WILD_TRACK_MIN_TILES && skip-- == 0) {
            x = i % CELL;
            z = i / CELL;
            break;
        }
    }
    trail->endX = trail->cellX * CELL + x;
    trail->endZ = trail->cellZ * CELL + z;

    // Back to the start. It keeps its direction for a while, then turns where it can.
    float tiles[WILD_TRACK_MAX_TILES + 1][2], points[WILD_TRACK_MAX_TILES + 1][2];
    int length = distance[z][x], facing = Roll(key, 'F', 4);
    for (int i = length; i >= 0; i--) {
        tiles[i][0] = (trail->cellX * CELL + x) * 16 + 8;
        tiles[i][1] = (trail->cellZ * CELL + z) * 16 + 8;
        int first = Roll(key, 0x200 + i, 3) == 0 ? Roll(key, 0x300 + i, 4) : facing;
        for (int j = 0; j < 4 && i > 0; j++) {
            int dir = (first + j) % 4, toX = x + sSteps[dir][0], toZ = z + sSteps[dir][1];
            if (CanStep(map, x, z, toX, toZ) && distance[toZ][toX] == i - 1) {
                x = toX;
                z = toZ;
                facing = dir;
                break;
            }
        }
    }
    // Round off the corners.
    for (int i = 0; i <= length; i++) {
        int reach = i < 2 ? i : 2;
        reach = length - i < reach ? length - i : reach;
        points[i][0] = points[i][1] = 0;
        for (int j = -reach; j <= reach; j++) {
            points[i][0] += tiles[i + j][0] / (2 * reach + 1);
            points[i][1] += tiles[i + j][1] / (2 * reach + 1);
        }
    }
    static WildTrackPrint prints[WILD_TRACK_PRINTS];
    int count = WildTracks_Walk(points, length + 1, STRIDE, TRACK_WIDTH, prints, WILD_TRACK_PRINTS);
    for (int i = 0; i < count; i++) {
        WildTrackPrint *print = &prints[i];
        int tileX = (int)floorf(print->x / 16) - trail->cellX * CELL, tileZ = (int)floorf(print->z / 16) - trail->cellZ * CELL;
        float dx = print->x - tiles[length][0], dz = print->z - tiles[length][1];
        if (tileX < 0 || tileZ < 0 || tileX >= CELL || tileZ >= CELL || map->ground[tileZ][tileX] == WILD_TRACK_NO_GROUND
            || dx * dx + dz * dz < 12 * 12) {
            continue;
        }
        print->ground = map->ground[tileZ][tileX];
        print->y = map->height[tileZ][tileX];
        trail->prints[trail->count++] = *print;
    }
    return trail->count != 0;
}

BOOL WildTracks_Lay(u32 key, const WildTrackMap *map, WildTrail *trail)
{
    // In the open if possible: trees and cliffs hide what lies right beside them.
    static WildTrackMap inner;
    Shrink(map, &inner);
    return Lay(key, &inner, trail) || Lay(key, map, trail);
}

void WildTracks_Clear(void)
{
    memset(sTrails, 0, sizeof(sTrails));
}

const WildTrail *WildTracks_Get(int index)
{
    return sTrails[index].count != 0 ? &sTrails[index] : NULL;
}

void WildTracks_SetFound(u32 key)
{
    sFound[sNextFound] = key;
    sNextFound = (sNextFound + 1) % FOUND_LIMIT;
}

BOOL WildTracks_IsFound(u32 key)
{
    for (int i = 0; i < FOUND_LIMIT; i++) {
        if (sFound[i] == key) {
            return TRUE;
        }
    }
    return FALSE;
}

// PLATINUM_DEBUG_TRACKS=<species>: every area that has room gets a trail of it; 1 leaves the species alone.
static int DebugSpecies(void)
{
    static int species = -1;
    if (species < 0) {
        const char *value = getenv("PLATINUM_DEBUG_TRACKS");
        species = value != NULL ? atoi(value) : 0;
    }
    return species;
}

static u8 Ground(u8 tile)
{
    if (TileBehavior_IsSand(tile)) {
        return WILD_TRACK_SAND;
    }
    if (TileBehavior_IsSnow(tile) || TileBehavior_IsShallowSnow(tile) || TileBehavior_IsDeepSnow(tile)) {
        return WILD_TRACK_SNOW;
    }
    return TileBehavior_IsMud(tile) || TileBehavior_IsDeepMud(tile) ? WILD_TRACK_MUD : WILD_TRACK_NO_GROUND;
}

static void ReadMap(FieldSystem *field, int zone, int cellX, int cellZ, WildTrackMap *map)
{
    fx32 hint = PlayerAvatar_GetPos(field->playerAvatar)->y;
    for (int z = 0; z < CELL; z++) {
        for (int x = 0; x < CELL; x++) {
            int tileX = cellX * CELL + x, tileZ = cellZ * CELL + z;
            u8 source;
            map->ground[z][x] = TerrainCollisionManager_CheckCollision(field, tileX, tileZ)
                ? WILD_TRACK_NO_GROUND
                : Ground(TerrainCollisionManager_GetTileBehavior(field, tileX, tileZ));
            if (map->ground[z][x] == WILD_TRACK_NO_GROUND) {
                continue;
            }
            map->height[z][x] = TerrainCollisionManager_GetHeight(field, hint, (tileX * 16 + 8) * FX32_ONE, (tileZ * 16 + 8) * FX32_ONE, &source) / (float)FX32_ONE;
            if (source == CALCULATED_HEIGHT_SOURCE_NONE) {
                map->ground[z][x] = WILD_TRACK_NO_GROUND;
            }
        }
    }
    // Not over people, items and rocks, wherever they happen to be now.
    const ObjectEvent *events = MapHeaderData_GetObjectEvents(field);
    // A neighboring zone's aren't known yet; the few prints under its people don't matter.
    int count = zone == field->location->mapHeaderID ? MapHeaderData_GetNumObjectEvents(field) : 0;
    for (int i = 0; i < count; i++) {
        int x = events[i].x - cellX * CELL, z = events[i].z - cellZ * CELL;
        if (x >= 0 && z >= 0 && x < CELL && z < CELL) {
            map->ground[z][x] = WILD_TRACK_NO_GROUND;
        }
    }
}

static BOOL InView(FieldSystem *field, const WildTrail *trail, int width, int height)
{
    int playerX = PlayerAvatar_GetXPos(field->playerAvatar), playerZ = PlayerAvatar_GetZPos(field->playerAvatar);
    for (int i = 0; i < trail->count; i++) {
        if (abs((int)(trail->prints[i].x / 16) - playerX) <= width && abs((int)(trail->prints[i].z / 16) - playerZ) <= height) {
            return TRUE;
        }
    }
    return FALSE;
}

static void Follow(FieldSystem *field, WildTrail *trail, u32 seed)
{
    const TrackZone *zone = FindZone(trail->map);
    u32 key = WildTracks_Key(seed, trail->map, trail->cellX, trail->cellZ, trail->block);
    if (key == 0 && DebugSpecies() != 0) {
        key = Mix(trail->cellX, trail->cellZ) | 1;
    }
    trail->key = key;
    // The beach where Snorlax sleeps (wild_scenes.h) has tracks of its own.
    BOOL scene = trail->map == MAP_HEADER_ROUTE_213 && trail->cellZ == 25 && (trail->cellX == 20 || trail->cellX == 21);
    if (key == 0 || zone == NULL || scene || (Nuzlocke_IsActive() && Nuzlocke_MapCounts(trail->map))) {
        return;
    }
    trail->level = zone->level;
    for (int attempt = 0; attempt < SPECIES_TRIES; attempt++) {
        u16 species = WildTracks_Species(key, trail->map, attempt);
        species = species != SPECIES_NONE ? WildRandomizer_MapSpecies(species, trail->level) : SPECIES_NONE;
        if (DebugSpecies() > 1) {
            species = DebugSpecies();
        }
        if (species != SPECIES_NONE && FootprintType_SpeciesHasPrint(species, 0)) {
            trail->species = species;
            break;
        }
    }
    if (trail->species != SPECIES_NONE) {
        static WildTrackMap map;
        ReadMap(field, trail->map, trail->cellX, trail->cellZ, &map);
        WildTracks_Lay(key, &map, trail);
    }
}

void WildTracks_Update(FieldSystem *field, int viewWidth, int viewHeight)
{
    const GameTime *now = SaveData_GetGameTime(field->saveData);
    int block = WildHerd_TimeBlock(RTC_ConvertDateToDay(&now->date), now->time.hour);
    int playerX = PlayerAvatar_GetXPos(field->playerAvatar), playerZ = PlayerAvatar_GetZPos(field->playerAvatar);
    if (!MapHeader_IsOnMainMatrix(field->location->mapHeaderID)) {
        WildTracks_Clear();
        return;
    }
    u32 seed = WorldSeed_Current(field->saveData);
    // A Pokémon that was fought is gone, but its tracks stay as long as someone looks at them.
    for (int i = 0; i < WILD_TRACK_TRAILS; i++) {
        WildTrail *trail = &sTrails[i];
        int dx = abs(trail->cellX * CELL + CELL / 2 - playerX), dz = abs(trail->cellZ * CELL + CELL / 2 - playerZ);
        if (trail->block != 0 && (dx > 2 * CELL || dz > 2 * CELL || (trail->block != block && !InView(field, trail, viewWidth, viewHeight)))) {
            memset(trail, 0, sizeof(*trail));
        }
    }
    for (int cellZ = (playerZ - viewHeight) >> 5; cellZ <= (playerZ + viewHeight) >> 5; cellZ++) {
        for (int cellX = (playerX - viewWidth) >> 5; cellX <= (playerX + viewWidth) >> 5; cellX++) {
            WildTrail *unused = NULL;
            BOOL known = FALSE;
            for (int i = 0; i < WILD_TRACK_TRAILS; i++) {
                known |= sTrails[i].block != 0 && sTrails[i].cellX == cellX && sTrails[i].cellZ == cellZ;
                unused = sTrails[i].block == 0 ? &sTrails[i] : unused;
            }
            if (known || unused == NULL || cellX < 0 || cellZ < 0
                || cellX >= MapMatrix_GetWidth(field->mapMatrix) || cellZ >= MapMatrix_GetHeight(field->mapMatrix)
                || !LandDataManager_CanEnterTile(field->landDataMan, cellX * CELL, cellZ * CELL)
                || !LandDataManager_GetRelativeLoadedMapsQuadrantOfTile(field->landDataMan, cellX * CELL, cellZ * CELL, NULL)) {
                continue;
            }
            unused->map = MapMatrix_GetMapHeaderIDAtCoords(field->mapMatrix, cellX, cellZ);
            unused->cellX = cellX;
            unused->cellZ = cellZ;
            unused->block = block;
            Follow(field, unused, seed);
        }
    }
}
