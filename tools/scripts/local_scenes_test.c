#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "constants/map_object.h"
#include "constants/overworld_weather.h"
#include "constants/species.h"
#include "generated/map_headers.h"
#include "generated/object_events_gfx.h"

#include "port/visuals/rare_events.h"
#include "../../src/port/visuals/local_scene_schedule.h"

static LocalScene Plan(int map, int hour, int weather, BOOL storm, BOOL sprites)
{
    LocalScene scene;
    LocalConditions now = { .hour = hour, .weather = weather, .stormSoon = storm, .sprites = sprites };
    LocalScenes_Plan(&scene, map, now, 1);
    return scene;
}

static LocalScene At(int map, int hour)
{
    return Plan(map, hour, OVERWORLD_WEATHER_CLEAR, FALSE, TRUE);
}

static void Timetable(void)
{
    assert(At(MAP_HEADER_ETERNA_FOREST, 20).actors[0].effect == LOCAL_EYES);
    assert(At(MAP_HEADER_ETERNA_FOREST, 12).actors[0].lift > 0);
    assert(At(MAP_HEADER_SUNYSHORE_CITY, 7).actors[0].species == SPECIES_SHINX);
    assert(!At(MAP_HEADER_SUNYSHORE_CITY, 17).count);
    assert(!At(MAP_HEADER_VALLEY_WINDWORKS_OUTSIDE, 5).count);
    assert(At(MAP_HEADER_VALLEY_WINDWORKS_OUTSIDE, 6).actors[0].species == SPECIES_DRIFLOON);
    LocalScene thunder = Plan(MAP_HEADER_VALLEY_WINDWORKS_OUTSIDE, 12, OVERWORLD_WEATHER_HEAVY_RAIN, TRUE, TRUE);
    assert(thunder.count == 3 && thunder.actors[0].species == SPECIES_SHINX);
    assert(!At(MAP_HEADER_ROUTE_223, 6).count && At(MAP_HEADER_ROUTE_223, 7).count == 2);
    assert(At(MAP_HEADER_ROUTE_230, 19).count == 4 && !At(MAP_HEADER_ROUTE_230, 20).count);
    assert(!Plan(MAP_HEADER_ROUTE_230, 12, OVERWORLD_WEATHER_HEAVY_RAIN, FALSE, TRUE).count);
    assert(At(MAP_HEADER_SPRING_PATH, 0).count && At(MAP_HEADER_FLOWER_PARADISE, 0).count);
}

static void WithoutSprites(void)
{
    assert(!Plan(MAP_HEADER_VALLEY_WINDWORKS_OUTSIDE, 12, OVERWORLD_WEATHER_CLEAR, FALSE, FALSE).count);
    assert(!Plan(MAP_HEADER_ETERNA_FOREST, 12, OVERWORLD_WEATHER_CLEAR, FALSE, FALSE).count);
    assert(Plan(MAP_HEADER_ETERNA_FOREST, 21, OVERWORLD_WEATHER_CLEAR, FALSE, FALSE).actors[0].effect == LOCAL_EYES);
    assert(Plan(MAP_HEADER_ROUTE_223, 12, OVERWORLD_WEATHER_CLEAR, FALSE, FALSE).actors[0].effect == LOCAL_WAKE);
    assert(Plan(MAP_HEADER_ROUTE_230, 12, OVERWORLD_WEATHER_CLEAR, FALSE, FALSE).actors[0].effect == LOCAL_PETALS);
}

static void Calendar(int map)
{
    int previous = -1;
    int seen = 0;
    for (int day = 0; day < 800; day++) {
        int variant = LocalScenes_DailyVariant(map, day);
        assert(variant == LocalScenes_DailyVariant(map, day));
        assert(variant >= 0 && variant < 3 && variant != previous);
        seen |= 1 << variant;
        previous = variant;
    }
    assert(seen == 7);
}

static BOOL Different(const LocalScene *a, const LocalScene *b)
{
    if (a->count != b->count) {
        return TRUE;
    }
    for (int i = 0; i < a->count; i++) {
        const LocalSceneActor *x = &a->actors[i], *y = &b->actors[i];
        if (x->graphics != y->graphics || x->species != y->species || x->effect != y->effect || x->dir != y->dir
            || x->x != y->x || x->z != y->z || x->lift != y->lift || x->dip != y->dip) {
            return TRUE;
        }
    }
    return FALSE;
}

// Include airborne actors and props when checking traveller paths.
static void CheckVariants(int map, int hour, int weather, BOOL sprites)
{
    static u16 tiles[1024][1024];
    int distinct = 0;
    int seen = 0;
    for (int tick = 0; tick < 30 * 30; tick++) {
        LocalScene scenes[3];
        for (int v = 0; v < 3; v++) {
            LocalConditions now = { .hour = hour, .weather = weather, .sprites = sprites, .variant = v };
            LocalScene *scene = &scenes[v];
            LocalScenes_Plan(scene, map, now, tick / 30.0f);
            assert(scene->count <= LOCAL_SCENE_CAPACITY);
            if (scene->count) {
                seen |= 1 << v;
                assert(scene->name);
            }
            if (sprites && !scene->name) {
                fprintf(stderr, "missing scene on map %d at hour %d\n", map, hour);
                abort();
            }
            for (int i = 0; i < scene->count; i++) {
                const LocalSceneActor *a = &scene->actors[i];
                assert(a->dir >= DIR_NORTH && a->dir <= DIR_EAST);
                assert(a->frame >= 0 && a->frame < (a->species ? 2 : 4));
                assert(sprites || !a->species);
                int x = lroundf(a->x), z = lroundf(a->z);
                assert(x > 0 && x < 1024 && z > 0 && z < 1024);
                assert(!a->graphics);
                BOOL water = a->effect == LOCAL_WAKE || map == MAP_HEADER_ROUTE_230;
                BOOL airborne = !water && (a->lift > 8 || !a->species);
                int id = map * 4 + water + 2 * airborne;
                if (tiles[x][z] != id) {
                    tiles[x][z] = id;
                    printf("local %d %d %d %d %d\n", map, x, z, water, airborne);
                }
            }
        }
        distinct |= Different(&scenes[0], &scenes[1]) | (Different(&scenes[1], &scenes[2]) << 1) | (Different(&scenes[0], &scenes[2]) << 2);
    }
    if ((sprites || seen) && (seen != 7 || distinct != 7)) {
        fprintf(stderr, "repeated daily routine on map %d at hour %d (sprites %d, pairs %d)\n", map, hour, sprites, distinct);
        abort();
    }
}

static void CheckPaths(int map, int hour, int weather)
{
    CheckVariants(map, hour, weather, TRUE);
    CheckVariants(map, hour, weather, FALSE);
}

static void RareCalendar(int id)
{
    const RareSighting *s = &gRareSightings[id];
    LocalConditions now = { .sprites = TRUE, .afterRain = TRUE };
    assert(s->name && s->clue && s->start != s->end && s->period > 0 && s->offset >= 0 && s->offset < s->period);
    for (int day = 1; day <= 65; day++) {
        for (now.hour = 0; now.hour < 24; now.hour++) {
            BOOL overnight = s->end < s->start;
            BOOL active = (day % s->period == s->offset && now.hour >= s->start && (overnight || now.hour < s->end))
                || (overnight && (day - 1) % s->period == s->offset && now.hour < s->end);
            int days = 0;
            if (!active) {
                days = now.hour >= s->start;
                while ((day + days) % s->period != s->offset) {
                    days++;
                }
            }
            assert(RareEvents_DaysAway(id, day, now.hour) == days);
            assert(RareEvents_Find(s->map, day, now) == (active ? id : RARE_NONE));
        }
    }
    now.hour = s->start;
    now.sprites = FALSE;
    assert(RareEvents_Find(s->map, s->offset, now) == (RareEvents_NeedsSprites(id) ? RARE_NONE : id));
    now.sprites = TRUE;
    now.weather = OVERWORLD_WEATHER_THUNDERSTORM;
    assert(RareEvents_Find(s->map, s->offset, now) == RARE_NONE);
    now.weather = OVERWORLD_WEATHER_CLOUDY;
    if (id == RARE_MOON || id == RARE_METEORS || id == RARE_SHADOW || id == RARE_FIREWORKS) {
        assert(RareEvents_Find(s->map, s->offset, now) == RARE_NONE);
    }
    now.afterRain = FALSE;
    if (id == RARE_STRANDED) {
        assert(RareEvents_Find(s->map, s->offset, now) == RARE_NONE);
    }
}

static void RarePaths(int id, BOOL sprites)
{
    const int map = gRareSightings[id].map;
    static u16 tiles[1024][1024];
    for (int tick = 0; tick < 30 * 24; tick++) {
        LocalScene scene;
        float t = tick / 30.0f;
        RareEvents_Plan(&scene, id, sprites, t, t - 12, t >= 6);
        assert(scene.event == id && scene.name && scene.count <= LOCAL_SCENE_CAPACITY);
        assert(scene.count || (id == RARE_SHADOW && t >= 14));
        for (int i = 0; i < scene.count; i++) {
            const LocalSceneActor *a = &scene.actors[i];
            assert(a->dir >= DIR_NORTH && a->dir <= DIR_EAST);
            assert(a->frame >= 0 && a->frame < (a->species ? 2 : 4));
            assert(sprites || !a->species);
            assert(a->fade >= 0 && a->fade <= 1);
            int x = lroundf(a->x), z = lroundf(a->z);
            assert(x > 0 && x < 1024 && z > 0 && z < 1024);
            BOOL water = id == RARE_LANTERNS || id == RARE_FRENZY || (id == RARE_STRANDED && z >= 838);
            if (tiles[x][z] != id) {
                tiles[x][z] = id;
                printf("rare %d %d %d %d 0\n", map, x, z, water);
            }
        }
        if (id == RARE_REUNION && tick == 450) {
            assert(scene.actors[0].x == 180 && scene.actors[0].effect == LOCAL_NOTE);
        }
        if (id == RARE_STRANDED && tick == 450) {
            assert(scene.actors[0].effect == LOCAL_WAKE);
        }
    }
}

static void RareInteractions(void)
{
    LocalScene scene;
    BOOL trail = FALSE;
    assert(RareEvents_Bit(RARE_PARADE) == 0x800);
    assert(RareEvents_Bit(RARE_FIREWORKS) == 0x800000);

    RareEvents_Plan(&scene, RARE_TREASURE, FALSE, 0, -1, trail);
    assert(scene.actors[0].effect == LOCAL_BOTTLE);
    assert(!RareEvents_InReach(&scene, 169, 872, &trail) && !trail);
    assert(!RareEvents_InReach(&scene, 175, 871, &trail) && trail);
    assert(!RareEvents_InReach(&scene, 175, 871, &trail));
    RareEvents_Plan(&scene, RARE_TREASURE, FALSE, 1, -1, trail);
    assert(scene.actors[0].effect == LOCAL_CROSS && scene.actors[1].effect == LOCAL_PRINT);
    assert(!RareEvents_InReach(&scene, 172, 872, &trail));
    assert(RareEvents_InReach(&scene, 170, 871, &trail));
    RareEvents_Plan(&scene, RARE_TREASURE, FALSE, 5, 1, trail);
    assert(scene.actors[0].effect == LOCAL_CHEST);

    trail = FALSE;
    RareEvents_Plan(&scene, RARE_HATCH, TRUE, 0, -1, trail);
    assert(scene.actors[0].effect == LOCAL_EGG);
    assert(!RareEvents_InReach(&scene, 561, 648, &trail));
    assert(RareEvents_InReach(&scene, 557, 650, &trail));
    RareEvents_Plan(&scene, RARE_HATCH, TRUE, 2, 1, trail);
    assert(scene.actors[0].species == SPECIES_TOGEPI);

    RareEvents_Plan(&scene, RARE_FUSION, TRUE, 0, -1, trail);
    assert(scene.count == 3 && scene.actors[0].species == SPECIES_MAGNEMITE);
    RareEvents_Plan(&scene, RARE_FUSION, TRUE, 4, 3, trail);
    assert(scene.count == 1 && scene.actors[0].species == SPECIES_MAGNETON);

    RareEvents_Plan(&scene, RARE_DOUBLE, TRUE, 0, -1, trail);
    assert(scene.actors[0].graphics == scene.actors[1].graphics);
    RareEvents_Plan(&scene, RARE_DOUBLE, TRUE, 1, 0, trail);
    assert(scene.actors[1].species == SPECIES_DITTO);
    RareEvents_Plan(&scene, RARE_FIREFLIES, TRUE, 3, 2, trail);
    assert(scene.count == 8 && scene.actors[6].species == SPECIES_VOLBEAT && scene.actors[7].species == SPECIES_ILLUMISE);
    RareEvents_Plan(&scene, RARE_FIREFLIES, FALSE, 3, 2, trail);
    assert(scene.count == 6 && scene.actors[0].effect == LOCAL_BEACON);
}

int main(int argc, char **argv)
{
    RareInteractions();
    for (int id = 1; id < RARE_END; id++) {
        RareCalendar(id);
        RarePaths(id, TRUE);
        if (!RareEvents_NeedsSprites(id)) {
            RarePaths(id, FALSE);
        }
    }
    Timetable();
    WithoutSprites();
    BOOL active[MAP_HEADER_COUNT] = { FALSE };
    for (int i = 1; i < argc; i++) {
        int map = atoi(argv[i]);
        active[map] = TRUE;
        Calendar(map);
        CheckPaths(map, 12, OVERWORLD_WEATHER_CLEAR);
    }
    CheckPaths(MAP_HEADER_VALLEY_WINDWORKS_OUTSIDE, 12, OVERWORLD_WEATHER_THUNDERSTORM);
    CheckPaths(MAP_HEADER_ETERNA_FOREST, 22, OVERWORLD_WEATHER_23);

    for (int map = 0; map < MAP_HEADER_COUNT; map++) {
        if (active[map]) {
            continue;
        }
        for (int hour = 0; hour < 24; hour++) {
            assert(!At(map, hour).count);
        }
    }
    assert(!Plan(MAP_HEADER_SNOWPOINT_CITY, 12, OVERWORLD_WEATHER_BLIZZARD, FALSE, TRUE).count);
    return 0;
}
