#include <stdlib.h>
#include <string.h>

#include "constants/field/map_tile_behaviors.h"
#include "constants/player_avatar.h"
#include "constants/species.h"
#include "generated/map_headers.h"

#include "port/visuals/field_flowers.h"

#include "field_wildlife_internal.h"

// Anchors are scenery, never map objects. Keep a chosen spot until it leaves the view.
typedef struct {
    Vec3 home, other;
    BOOL found;
    float search, age, alarm, blend;
} Habitat;

typedef struct {
    Vec3 pos;
    int facing;
    float time;
} Step;

typedef struct {
    Step steps[48];
    int count, head, stride;
} Trail;

static struct {
    Habitat flowers, fall, marsh, dance, plaza, grass;
    Trail snow, mime;
    Vec3 insect, shadow, mimic, runner, flight;
    float dart, ride, lastRide, haunt, ghostStart, banished;
    int ghostDir;
    BOOL riding, emerging;
} sRoutines;

void WildlifeRoutines_Reset(void)
{
    memset(&sRoutines, 0, sizeof(sRoutines));
    sRoutines.ghostDir = -1;
}

BOOL FieldWildlife_Haunted(int map)
{
    return (map >= MAP_HEADER_OLD_CHATEAU && map <= MAP_HEADER_OLD_CHATEAU_BACK_EAST_ROOM)
        || (map >= MAP_HEADER_ROUTE_209_LOST_TOWER_1F && map <= MAP_HEADER_ROUTE_209_LOST_TOWER_5F);
}

static float Range(Vec3 a, Vec3 b)
{
    return hypotf(a.x - b.x, a.z - b.z);
}

static Vec3 Offset(Vec3 p, float x, float y, float z)
{
    return (Vec3) { p.x + x, p.y + y, p.z + z };
}

static Vec3 Mix(Vec3 a, Vec3 b, float t)
{
    return Offset(a, (b.x - a.x) * t, (b.y - a.y) * t, (b.z - a.z) * t);
}

static Vec3 WalkToward(Vec3 a, Vec3 b, float step)
{
    return Mix(a, b, fminf(1, step / fmaxf(0.01f, Range(a, b))));
}

static Vec3 Direction(int dir)
{
    return (Vec3) { (dir == DIR_EAST) - (dir == DIR_WEST), 0, (dir == DIR_SOUTH) - (dir == DIR_NORTH) };
}

static int Pose(int dir)
{
    return dir == DIR_NORTH ? BACK : dir == DIR_SOUTH ? FRONT
                                                      : SIDE;
}

static int Face(Vec3 from, Vec3 to)
{
    if (fabsf(to.x - from.x) > fabsf(to.z - from.z)) {
        return to.x > from.x ? DIR_EAST : DIR_WEST;
    }
    return to.z > from.z ? DIR_SOUTH : DIR_NORTH;
}

static BOOL Chance(const WildlifeFrame *v, int species, float probability)
{
    return v->debug ? v->debug == species : Random(v->seed, species) < probability;
}

static BOOL WaterTile(u8 tile)
{
    return tile == TILE_BEHAVIOR_WATER_RIVER || tile == TILE_BEHAVIOR_WATER_SEA;
}

static BOOL Wetland(u8 tile)
{
    return WaterTile(tile) || tile == TILE_BEHAVIOR_SHALLOW_WATER || (tile >= TILE_BEHAVIOR_MUD && tile <= TILE_BEHAVIOR_MUD_DEEP_WITH_GRASS);
}

static BOOL FloorAt(const WildlifeFrame *v, Vec3 *p)
{
    int x = (int)floorf(p->x / 16), z = (int)floorf(p->z / 16);
    u8 tile = TileBehavior(v->field, x, z);
    return tile != 255 && !Wetland(tile) && tile != TILE_BEHAVIOR_WATERFALL && !TerrainCollisionManager_CheckCollision(v->field, x, z)
        && GroundHeight(v->field, p->x, p->z, v->player.y, &p->y) && fabsf(p->y - v->player.y) < 9;
}

static BOOL Suitable(const WildlifeFrame *v, int species, int x, int z, Vec3 *home, Vec3 *other)
{
    u8 tile = TileBehavior(v->field, x, z);
    if (tile == 255) {
        return FALSE;
    }
    *home = (Vec3) { 16 * x + 8, v->player.y, 16 * z + 8 };
    switch (species) {
    case SPECIES_BEAUTIFLY:
        if (!FieldFlowers_AtTile(v->field, x, z) && tile != TILE_BEHAVIOR_TALL_GRASS) {
            return FALSE;
        }
        if (!FloorAt(v, home)) {
            return FALSE;
        }
        home->z += FIELD_FLOWER_SOUTH;
        return TRUE;
    case SPECIES_MAGIKARP:
        if (tile != TILE_BEHAVIOR_WATERFALL || TileBehavior(v->field, x - 1, z) != tile || TileBehavior(v->field, x + 1, z) != tile
            || !WaterTile(TileBehavior(v->field, x, z + 1)) || !WaterTile(TileBehavior(v->field, x, z - 1))) {
            return FALSE;
        }
        *other = Offset(*home, 0, 0, -18);
        home->z += 20;
        return GroundHeight(v->field, home->x, home->z, v->player.y, &home->y)
            && GroundHeight(v->field, other->x, other->z, v->player.y, &other->y);
    case SPECIES_WOOPER:
        if (!Wetland(tile)) {
            return FALSE;
        }
        for (int i = -1; i <= 1; i++) {
            if (!Wetland(TileBehavior(v->field, x + i, z)) || !Wetland(TileBehavior(v->field, x + i, z + 1))) {
                return FALSE;
            }
        }
        return GroundHeight(v->field, home->x, home->z, v->player.y, &home->y);
    case SPECIES_YANMA:
        return tile == TILE_BEHAVIOR_TALL_GRASS && FloorAt(v, home);
    case SPECIES_MIME_JR:
        return tile == TILE_BEHAVIOR_NONE && FloorAt(v, home) && !ObjectNear(v->field, home->x, home->z, 24);
    default:
        return FloorAt(v, home) && !ObjectNear(v->field, home->x, home->z, 16);
    }
}

static BOOL Seek(const WildlifeFrame *v, Habitat *h, int species)
{
    if (h->found && Range(h->home, v->player) < 224) {
        return TRUE;
    }
    if (v->time < h->search) {
        return FALSE;
    }
    *h = (Habitat) { .search = v->time + 1, .alarm = -10 };
    float best = 1000;
    for (int dz = -9; dz <= 9; dz++) {
        for (int dx = -10; dx <= 10; dx++) {
            int x = (int)(v->player.x / 16) + dx, z = (int)(v->player.z / 16) + dz;
            float distance = hypotf(dx, dz);
            float score = distance;
            if (species == SPECIES_MIME_JR || species == SPECIES_VOLBEAT || species == SPECIES_BEAUTIFLY) {
                score = fabsf(distance - 4.5f) + fabsf(dz) * 0.6f + (dx < 0 ? 0 : 0.3f);
            }
            Vec3 home, other = { 0 };
            if (score >= best || !Suitable(v, species, x, z, &home, &other)) {
                continue;
            }
            h->found = TRUE;
            h->home = home;
            h->other = other;
            best = score;
        }
    }
    if (h->found && species == SPECIES_BEAUTIFLY) {
        h->other = h->home;
        for (int i = 0; i < 12; i++) {
            Vec3 target, unused;
            int x = (int)(h->home.x / 16) + (i & 1 ? -1 : 1) * (2 + i / 4);
            int z = (int)(h->home.z / 16) + i % 3 - 1;
            if (Suitable(v, species, x, z, &target, &unused)) {
                h->other = target;
                break;
            }
        }
        sRoutines.insect = h->home;
    }
    return h->found;
}

static BOOL Startled(const WildlifeFrame *v, Habitat *h, int species)
{
    float distance = Range(h->home, v->player);
    if (distance < 19 || (v->speed > 8 && distance < Wildlife_AlarmRange(species))) {
        h->alarm = v->time;
    }
    return v->time - h->alarm < 1.4f || (distance < 76 && h->alarm >= 0 && FieldWildlife_Trust(species) < 0.24f);
}

static void Splash(Vec3 p, float age)
{
    if (age < 0 || age > 0.52f) {
        return;
    }
    float u = age / 0.52f;
    for (int i = 0; i < 7; i++) {
        float a = i * TAU / 7;
        Vec3 q = Offset(p, 14 * u * cosf(a), 2 + (28 + 9 * (i % 3)) * u * (1 - u), 10 * u * sinf(a));
        Wildlife_Puff(q, 2.7f - 1.5f * u, 1 - u * u, GX_RGB(24, 30, 31));
    }
}

static void Butterfly(const WildlifeFrame *v)
{
    Habitat *h = &sRoutines.flowers;
    if (!Seek(v, h, SPECIES_BEAUTIFLY)) {
        return;
    }
    float t = v->time, trust = FieldWildlife_Trust(SPECIES_BEAUTIFLY);
    float d = Range(h->home, v->player);
    BOOL scatter = v->speed > 8 && Range(v->player, sRoutines.insect) < Wildlife_AlarmRange(SPECIES_BEAUTIFLY);
    if (scatter || (v->still == 0 && h->blend > 0.5f)) {
        h->alarm = t;
    }
    float away = 1 - Smooth(0.5f, 2.5f, t - h->alarm);
    float circle = v->avatar == PLAYER_AVATAR_WALKING && d < 116 ? Smooth(0.06f, 0.54f, trust) : 0;
    float land = circle * Smooth(0.66f, 0.98f, trust);
    h->blend = land;
    float hop = (1 - cosf(t * 1.4f)) * 0.5f;
    Vec3 target = Mix(h->home, h->other, hop);
    target.y += 8 + 26 * hop * (1 - hop) + 2 * sinf(6 * t);
    target = Offset(target, (h->home.x < v->player.x ? -1 : 1) * 32 * away, 35 * away, 0);
    Vec3 orbit = Offset(v->player, 26 * cosf(t * 3), 28 + 3 * sinf(5 * t), 17 * sinf(t * 3));
    Vec3 hat = Offset(v->player, v->view->up.x * 20, v->view->up.y * 20, v->view->up.z * 20);
    target = Mix(target, Mix(orbit, hat, land), circle);
    sRoutines.insect = Mix(sRoutines.insect, target, fminf(1, v->delta * 9));
    Vec3 p = sRoutines.insect;
    int flap = (int)(t * (land > 0.98f ? 2 : 12)) & 1;
    Wildlife_Sprite(SPECIES_BEAUTIFLY, p, FRONT + flap, FALSE, 0, 0.77f, 0.16f * sinf(4 * t) * (1 - land), away > 0 ? "flutter" : land > 0.98f ? "perch"
            : circle > 0                                                                                                                       ? "orbit"
                                                                                                                                               : "nectar");
}

static void Waterfall(const WildlifeFrame *v)
{
    Habitat *h = &sRoutines.fall;
    if (!Seek(v, h, SPECIES_MAGIKARP)) {
        return;
    }
    BOOL wary = Startled(v, h, SPECIES_MAGIKARP);
    const float period = 1.64f;
    if (!wary || fmodf(h->age, period) > 0.22f) {
        h->age += v->delta;
    }
    int jump = (int)(h->age / period);
    float age = fmodf(h->age, period);
    BOOL success = Random(v->seed, jump + 50) < 0.12f;
    for (int i = 0; i < 3; i++) {
        // Stagger the queue so the three fish don't overlap in a narrow channel.
        Vec3 pool = Offset(h->home, (i - 1) * 11, 1, i == 1 ? 18 : 4);
        Vec3 p = Offset(pool, 0, 0, 2 * sinf(3 * v->time + i));
        float bury = 0.48f;
        const char *action = wary ? "hesitate" : "queue";
        float tilt = 0;
        if (jump % 3 == i && age >= 0.25f) {
            float u = fminf(1, (age - 0.25f) / 1.04f);
            float arch = 4 * u * (1 - u);
            float rise = h->other.y - p.y;
            // Rise in front of the falls. Only cross the lip once the whole sprite clears it.
            if (success) {
                p.y += rise * u + (rise * 0.25f + 26) * arch;
                p.z += (h->other.z - p.z) * Smooth(0.45f, 1, u);
            } else {
                p.y += (0.38f * rise + 21 + 10 * i) * arch;
            }
            p.x += (h->home.x - p.x) * 0.24f * arch;
            tilt = (i == 1 ? 1 : -1) * (0.5f - u) * 1.8f * Smooth(0, 0.35f, arch);
            bury *= 1 - Smooth(0, 0.25f, arch);
            action = success ? "crest" : "leap";
            Splash(pool, age - 0.25f);
            if (u == 1) {
                Splash(p, age - 1.29f);
                if (success) {
                    bury = fminf(1, bury + 3 * (age - 1.29f));
                }
            }
        }
        Wildlife_Sprite(SPECIES_MAGIKARP, p, SIDE + ((int)(v->time * 9 + i) & 1), i == 1, bury, 0.84f, tilt, action);
    }
}

static void Marsh(const WildlifeFrame *v)
{
    Habitat *h = &sRoutines.marsh;
    if (!Seek(v, h, SPECIES_WOOPER)) {
        return;
    }
    float trust = FieldWildlife_Trust(SPECIES_WOOPER);
    BOOL dive = Startled(v, h, SPECIES_WOOPER);
    float goal = dive ? 0 : 0.18f + 0.82f * trust;
    if (h->age == 0) {
        h->blend = goal;
    }
    h->age += v->delta;
    h->blend += (goal - h->blend) * fminf(1, (dive ? 9 : 2.5f) * v->delta);
    for (int i = 0; i < 5; i++) {
        int col = i == 0 ? 0 : (i & 1 ? -1 : 1) * ((i + 1) / 2);
        Vec3 p = Offset(h->home, 9.5f * col, 2.8f, abs(col) == 1 ? 15 : 6);
        float emerge = Smooth(0.025f + i * 0.17f, 0.23f + i * 0.17f, h->blend);
        float tilt = 0.24f * sinf(3 * v->time) * Smooth(0.7f, 1, trust);
        float bury = 1 - emerge * (0.46f + trust * 0.49f);
        if (h->alarm >= 0) {
            Splash(p, v->time - h->alarm - 0.06f * i);
        }
        if (dive) {
            float u = fmodf(v->time + i * 0.37f, 1);
            Wildlife_Puff(Offset(p, 2 * sinf(6 * u), 1 + u * 6, 0), 1.7f, 1 - u, GX_RGB(23, 30, 31));
        }
        Wildlife_Sprite(SPECIES_WOOPER, p, FRONT, FALSE, bury, 0.87f, tilt, dive ? "dive" : trust > 0.75f ? "tilt"
                                                                                                          : "peek");
    }
}

static Step *Past(Trail *trail, int ago)
{
    return &trail->steps[(trail->head + NELEMS(trail->steps) - ago) % NELEMS(trail->steps)];
}

static void Remember(Trail *trail, const WildlifeFrame *v, BOOL turns)
{
    const Step *last = Past(trail, 0);
    if (!trail->count || Range(last->pos, v->player) >= 4 || (turns && last->facing != v->facing)) {
        trail->stride = (trail->stride + 1) % 3;
        trail->head = (trail->head + 1) % NELEMS(trail->steps);
        if (trail->count < NELEMS(trail->steps)) {
            trail->count++;
        }
        *Past(trail, 0) = (Step) { v->player, v->facing, v->time };
    }
}

static void Mime(const WildlifeFrame *v)
{
    Habitat *h = &sRoutines.plaza;
    BOOL placed = h->found && Range(h->home, v->player) < 224;
    if (!Seek(v, h, SPECIES_MIME_JR)) {
        return;
    }
    Trail *trail = &sRoutines.mime;
    if (!placed) {
        sRoutines.mimic = h->home;
        h->other = v->player;
        trail->count = 0;
    }
    Remember(trail, v, TRUE);
    int ago = 0;
    while (ago + 1 < trail->count && Past(trail, ago)->time > v->time - 0.38f) {
        ago++;
    }
    const Step *step = Past(trail, ago);
    float trust = FieldWildlife_Trust(SPECIES_MIME_JR);
    float near = Smooth(0.15f, 0.85f, trust);
    Vec3 p = sRoutines.mimic;
    BOOL turn = v->time - Past(trail, 0)->time < 1.4f;
    if (turn && h->blend > 0) {
        // Copy the next step from wherever Mime Jr. stopped to watch.
        h->other = Offset(step->pos, h->home.x - p.x, 0, h->home.z - p.z);
    }
    h->blend = turn ? 0 : near;
    Vec3 target = Offset(h->home, step->pos.x - h->other.x, 0, step->pos.z - h->other.z);
    Vec3 closer = WalkToward(target, v->player, fmaxf(0, Range(v->player, target) - 30));
    target = Mix(target, closer, h->blend);
    if (Range(target, h->home) > 85) {
        target = WalkToward(h->home, target, 85);
    }
    Vec3 next = WalkToward(p, target, v->delta * (turn ? 82 : 29));
    if (Range(next, v->player) >= 20 && FloorAt(v, &next) && !ObjectNear(v->field, next.x, next.z, 13)) {
        sRoutines.mimic = next;
    }
    float stride = Range(p, sRoutines.mimic);
    p = sRoutines.mimic;
    BOOL moving = stride > 0.05f;
    int dir = turn ? step->facing : Face(p, v->player);
    float tilt = moving || turn ? 0 : 0.28f * near * sinf(2.8f * v->time);
    if (Wildlife_Visible(p)) {
        DrawFootShadow(v->view, p, 0, 42);
    }
    Wildlife_Sprite(SPECIES_MIME_JR, p, Pose(dir) + (moving && ((int)(v->time * 9) & 1)), dir == DIR_EAST, 0, 1, tilt, turn ? "mimic" : moving ? "approach"
            : near > 0.8f                                                                                                                      ? "tilt"
                                                                                                                                               : "watch");
}

static BOOL InSnow(const WildlifeFrame *v, Vec3 p)
{
    u8 tile = TileBehavior(v->field, (int)floorf(p.x / 16), (int)floorf(p.z / 16));
    return TileBehavior_IsSnow(tile) || TileBehavior_IsSnowWithShadows(tile);
}

static void SnowTrail(const WildlifeFrame *v)
{
    Trail *trail = &sRoutines.snow;
    if (!InSnow(v, v->player)) {
        trail->count = 0;
        return;
    }
    Remember(trail, v, FALSE);
    if (trail->count < 14) {
        return;
    }
    float trust = FieldWildlife_Trust(SPECIES_SNEASEL);
    float lag = 13 - trust * 7;
    int index = (int)lag;
    Vec3 p = Mix(Past(trail, index)->pos, Past(trail, index - 1)->pos, index - lag);
    Vec3 look = Direction(v->facing);
    float dx = p.x - v->player.x, dz = p.z - v->player.z;
    BOOL spotted = dx * look.x + dz * look.z > 0.45f * Range(p, v->player) || Range(p, v->player) < 19;
    sRoutines.dart = fmaxf(0, fminf(1, sRoutines.dart + (spotted ? 3.8f : -1.7f) * v->delta));
    float dart = sRoutines.dart;
    int dir = Past(trail, index)->facing;
    Vec3 forward = Direction(dir);
    Vec3 cover = Offset(p, -26 * forward.z, 0, 26 * forward.x);
    if (InSnow(v, cover) && FloorAt(v, &cover)) {
        p = Mix(p, cover, dart);
    }
    if (dart > 0 && dart < 1) {
        for (int i = 0; i < 5; i++) {
            Wildlife_Puff(Offset(p, 8 * sinf(i * 3.6f), 3 + 7 * sinf(dart * TAU / 2), 3 * cosf(i)), 4, 1 - dart, GX_RGB(28, 30, 31));
        }
    }
    // A smaller set of prints beside the player's own trail.
    for (int i = index + 1; i < trail->count; i++) {
        if (i % 3 != trail->stride) {
            continue;
        }
        const Step *foot = Past(trail, i);
        float age = v->time - foot->time;
        Vec3 f = Direction(foot->facing);
        Vec3 q = Offset(foot->pos, -5 * f.z, 0.6f, 5 * f.x);
        if (age < 11 && Wildlife_Visible(q)) {
            BeginLayer(0.46f * (1 - Smooth(7, 11, age)), GX_RGB(9, 14, 21));
            WorldQuad(&v->view->origin, q, (Vec3) { 2, 0, 0 }, (Vec3) { 0, 0, 2.5f });
            G3_End();
        }
    }
    if (dart >= 1) {
        return;
    }
    if (v->speed < 8) {
        dir = Face(p, v->player);
    }
    int pose = Pose(dir) + ((v->speed > 8 || dart > 0 || (trust > 0 && trust < 1)) && ((int)(v->time * 8) & 1));
    Wildlife_Sprite(SPECIES_SNEASEL, p, pose, dir == DIR_EAST, fmaxf(Smooth(0.5f, 1, dart), 1 - Smooth(14, 19, trail->count)), 1, 0, dart > 0 ? "hide" : trust > 0 ? "creep"
                                                                                                                                                                   : "track");
}

static void Dragonfly(const WildlifeFrame *v)
{
    BOOL cycle = v->avatar == PLAYER_AVATAR_CYCLING;
    float t = v->time;
    if (!sRoutines.riding && !cycle) {
        Habitat *h = &sRoutines.grass;
        if (!Seek(v, h, SPECIES_YANMA)) {
            return;
        }
        // Short bursts between two hovering positions.
        float dart = tanhf(6 * sinf(2.4f * t));
        sRoutines.runner = Offset(h->home, 14 * dart, 16 + 2 * sinf(t * 7), 7 * sinf(t * 2.4f));
        Wildlife_Sprite(SPECIES_YANMA, sRoutines.runner, SIDE + ((int)(t * 15) & 1), cosf(t * 2.4f) > 0, 0, 0.9f, 0, "hover");
        return;
    }
    if (!sRoutines.riding) {
        if (!sRoutines.grass.found || Range(v->player, sRoutines.runner) > 112) {
            sRoutines.runner = Offset(v->player, -70, 17, 25);
        }
        sRoutines.ride = 0;
        sRoutines.flight = Direction(v->facing);
        sRoutines.riding = TRUE;
        sRoutines.lastRide = t;
    }
    BOOL race = cycle && v->speed > 15;
    if (race) {
        sRoutines.flight = v->motion;
        sRoutines.lastRide = t;
        sRoutines.ride += v->delta;
    }
    Vec3 dir = sRoutines.flight;
    float idle = t - sRoutines.lastRide;
    float lead = race ? 22 + 34 * sinf(sRoutines.ride * 2.3f - 1.35f) : 16;
    float exit = Smooth(3.5f, 6, idle);
    if (exit >= 1 && !race) {
        if (!cycle) {
            sRoutines.riding = FALSE;
        }
        return;
    }
    Vec3 target = Offset(v->player, dir.x * lead - dir.z * 26 + 180 * exit, 17 + 3 * sinf(7 * t) + 60 * exit, dir.z * lead + dir.x * 26);
    if (Range(sRoutines.runner, target) > 160 && race) {
        sRoutines.runner = Offset(v->player, -dir.x * 86, 24, -dir.z * 86);
    }
    sRoutines.runner = Mix(sRoutines.runner, target, fminf(1, v->delta * 10));
    Vec3 p = sRoutines.runner;
    int facing = race ? v->facing : exit > 0 ? DIR_EAST
                                             : Face(p, v->player);
    Wildlife_Sprite(SPECIES_YANMA, p, Pose(facing) + ((int)(t * 15) & 1), facing == DIR_EAST, 0, 0.9f, race ? -0.15f * dir.x : 0, race ? (lead > 22 ? "overtake" : "race") : exit > 0 ? "depart"
                                                                                                                                                                                      : "hover");
}

static void Ghost(const WildlifeFrame *v)
{
    float t = v->time;
    if (sRoutines.ghostDir != v->facing && !sRoutines.emerging) {
        sRoutines.ghostDir = v->facing;
        sRoutines.ghostStart = t;
        sRoutines.haunt = 0;
    }
    if (t < sRoutines.banished) {
        return;
    }
    float age = t - sRoutines.ghostStart;
    Vec3 look = Direction(v->facing);
    Vec3 p = Offset(v->player, -look.x * 25 + look.z * 16, 0.9f, -look.z * 25 - look.x * 16);
    if (!sRoutines.emerging) {
        sRoutines.haunt = fminf(age, v->still);
        sRoutines.shadow = p;
        if (sRoutines.haunt > 4 && FieldWildlife_Trust(SPECIES_HAUNTER) > 0.58f) {
            sRoutines.emerging = TRUE;
            sRoutines.ghostStart = t;
        }
    }
    float rise = sRoutines.emerging ? t - sRoutines.ghostStart : 0;
    float fade = sRoutines.emerging ? 1 - Smooth(0.2f, 1.2f, rise) : Smooth(0.4f, 1.6f, age);
    p = sRoutines.shadow;
    if (fade > 0 && Wildlife_Visible(p)) {
        BeginLayer(0.91f * fade, GX_RGB(3, 0, 6));
        WorldQuad(&v->view->origin, p, (Vec3) { 18, 0, 0 }, (Vec3) { 0, 0, 14 });
        G3_End();
    }
    if (!sRoutines.emerging && age < 1.35f) {
        return;
    }
    float grin = Smooth(1.7f, 3.6f, sRoutines.haunt);
    if (!sRoutines.emerging) {
        Wildlife_Sprite(SPECIES_HAUNTER, p, FRONT, FALSE, 0.96f - grin * 0.79f, 1, 0, grin > 0.5f ? "grin" : "shadow");
        return;
    }
    if (rise > 3.9f) {
        sRoutines.emerging = FALSE;
        sRoutines.banished = t + 28;
        sRoutines.ghostStart = sRoutines.banished;
        return;
    }
    float depart = Smooth(1.65f, 3.9f, rise);
    p = Offset(p, (sRoutines.ghostDir == DIR_EAST ? -1 : 1) * depart * 112, 14 * Smooth(0, 1, rise) + 3 * sinf(11 * rise), -depart * 52);
    Wildlife_Sprite(SPECIES_HAUNTER, p, (depart > 0.1f ? SIDE : FRONT) + ((int)(rise * 8) & 1), sRoutines.ghostDir != DIR_EAST, 0.17f * (1 - Smooth(0, 0.7f, rise)) + Smooth(0.46f, 0.85f, depart), 1, 0.18f * sinf(11 * rise), depart > 0 ? "vanish" : "laugh");
}

static void Dance(const WildlifeFrame *v)
{
    Habitat *h = &sRoutines.dance;
    if (!Seek(v, h, SPECIES_VOLBEAT)) {
        return;
    }
    float t = v->time;
    if (v->speed > 80 && Range(h->home, v->player) < 112) {
        h->alarm = t;
        h->age = 0;
    }
    h->age += v->delta;
    float together = Smooth(1.7f, 5, h->age);
    float circle = together * Smooth(0.08f, 0.92f, FieldWildlife_Trust(SPECIES_VOLBEAT)) * (1 - Smooth(68, 128, Range(v->player, h->home)));
    Vec3 center = Mix(h->home, v->player, circle);
    float scatter = h->alarm >= 0 ? 1 - Smooth(0, 2.8f, t - h->alarm) : 0;
    for (int i = 0; i < 6; i++) {
        BOOL leader = i == 5;
        float a = i * TAU / 6 + t * 1.42f;
        float radius = 34 + 46 * scatter + 13 * sinf(t * 3 + i * 1.7f) * (1 - together);
        Vec3 p = Offset(center, radius * cosf(a), 17 + 5 * sinf(2 * a + t), radius * sinf(a));
        if (leader) {
            p.y += 55 * (1 - Smooth(0.5f, 3.8f, h->age));
        }
        float wave = 0.5f + 0.5f * cosf(t * 4.7f + (1 - together) * (2 * i + t * (i % 3)));
        float flash = wave * wave;
        Wildlife_Sprite(leader ? SPECIES_ILLUMISE : SPECIES_VOLBEAT, p, SIDE + ((int)(t * 10 + i) & 1), sinf(a) < 0, 0, 0.84f, 0.13f * cosf(a), scatter > 0 ? "scatter" : circle > 0.85f ? "ring"
                : together > 0.8f                                                                                                                                                        ? "sync"
                                                                                                                                                                                         : "flash");
        Vec3 light = Offset(p, sinf(a) < 0 ? -5 : 5, 6, 4);
        GXRgb color = leader ? GX_RGB(31, 15, 31) : GX_RGB(30, 31, 8);
        Wildlife_Puff(light, 6 + 8 * flash, 0.2f + 0.45f * flash, color);
        Wildlife_Puff(light, 3.5f + 1.5f * flash, 0.46f + 0.54f * flash, GX_RGB(31, 31, 23));
    }
}

void WildlifeRoutines_Draw(const WildlifeFrame *v)
{
    int map = v->map;
    if (FieldWildlife_Haunted(map)) {
        if (Chance(v, SPECIES_HAUNTER, 0.8f)) {
            Ghost(v);
        }
        return;
    }
    if (v->cave) {
        return;
    }
    BOOL forest = v->region == FIELD_ATMOSPHERE_FOREST;
    BOOL lake = map == MAP_HEADER_LAKE_VERITY || map == MAP_HEADER_LAKE_VALOR || map == MAP_HEADER_LAKE_ACUITY;
    BOOL river = map == MAP_HEADER_ROUTE_205_NORTH || map == MAP_HEADER_ROUTE_205_SOUTH || map == MAP_HEADER_ROUTE_209;
    BOOL flowers = map == MAP_HEADER_FLOAROMA_TOWN || map == MAP_HEADER_FLOAROMA_MEADOW;
    BOOL marsh = map == MAP_HEADER_ROUTE_212_SOUTH || (map >= MAP_HEADER_GREAT_MARSH_1 && map <= MAP_HEADER_GREAT_MARSH_6);
    if (v->region == FIELD_ATMOSPHERE_SNOW && Chance(v, SPECIES_SNEASEL, 0.64f)) {
        SnowTrail(v);
    }
    if ((map == MAP_HEADER_ROUTE_208 || map == MAP_HEADER_ROUTE_210_NORTH || map == MAP_HEADER_POKEMON_LEAGUE) && Chance(v, SPECIES_MAGIKARP, 1)) {
        Waterfall(v);
    }
    if (marsh && Chance(v, SPECIES_WOOPER, 1)) {
        Marsh(v);
    }
    if (v->night) {
        if (v->calm && (forest || river || lake || map == MAP_HEADER_ROUTE_203) && Chance(v, SPECIES_VOLBEAT, 0.7f)) {
            Dance(v);
        }
        return;
    }
    if (!v->calm) {
        return;
    }
    if ((flowers || map == MAP_HEADER_ROUTE_204_SOUTH || map == MAP_HEADER_ROUTE_204_NORTH) && Chance(v, SPECIES_BEAUTIFLY, flowers ? 1 : 0.52f)) {
        Butterfly(v);
    }
    if ((map == MAP_HEADER_HEARTHOME_CITY || map == MAP_HEADER_JUBILIFE_CITY) && Chance(v, SPECIES_MIME_JR, 0.58f)) {
        Mime(v);
    }
    if ((map == MAP_HEADER_ROUTE_206 || map == MAP_HEADER_ROUTE_201 || map == MAP_HEADER_ROUTE_202 || river || lake) && Chance(v, SPECIES_YANMA, 0.75f)) {
        Dragonfly(v);
    }
}
