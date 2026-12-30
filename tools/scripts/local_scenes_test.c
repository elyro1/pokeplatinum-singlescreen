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

static LocalScene Plan(int map, int hour, int month, int weather, BOOL storm, BOOL afterRain, BOOL sprites, float time)
{
    LocalScene scene;
    LocalConditions now = { hour, month, weather, storm, afterRain, sprites, 0 };
    LocalScenes_Plan(&scene, map, now, time);
    return scene;
}

static LocalScene At(int map, int hour)
{
    return Plan(map, hour, 4, OVERWORLD_WEATHER_CLEAR, FALSE, FALSE, TRUE, 1);
}

static void Timetable(void)
{
    assert(At(MAP_HEADER_TWINLEAF_TOWN, 12).count == 5);
    assert(!At(MAP_HEADER_TWINLEAF_TOWN, 19).count);
    assert(!Plan(MAP_HEADER_TWINLEAF_TOWN, 12, 4, OVERWORLD_WEATHER_THUNDERSTORM, TRUE, FALSE, TRUE, 1).count);
    assert(!At(MAP_HEADER_ROUTE_201, 4).count && !At(MAP_HEADER_ROUTE_201, 9).count);
    LocalScene family = At(MAP_HEADER_ROUTE_201, 5);
    assert(family.count == 3 && family.actors[0].species == SPECIES_BIBAREL && family.actors[2].species == SPECIES_BIDOOF);
    assert(At(MAP_HEADER_JUBILIFE_CITY, 8).count == 4 && At(MAP_HEADER_JUBILIFE_CITY, 18).count == 6);
    assert(At(MAP_HEADER_JUBILIFE_CITY, 12).actors[2].species == SPECIES_PACHIRISU);
    assert(At(MAP_HEADER_OREBURGH_CITY, 12).actors[1].effect == LOCAL_CRATE);
    assert(At(MAP_HEADER_OREBURGH_CITY, 17).actors[1].graphics == OBJ_EVENT_GFX_WORKER);
    assert(At(MAP_HEADER_FLOAROMA_TOWN, 12).count > Plan(MAP_HEADER_FLOAROMA_TOWN, 12, 8, 0, FALSE, FALSE, TRUE, 1).count);
    assert(At(MAP_HEADER_ETERNA_FOREST, 20).actors[0].effect == LOCAL_EYES);
    assert(At(MAP_HEADER_ETERNA_FOREST, 12).actors[0].lift > 0);
    assert(At(MAP_HEADER_CANALAVE_CITY, 12).actors[0].effect == LOCAL_CRATE);
    assert(At(MAP_HEADER_POKEMON_LEAGUE, 12).actors[0].dir == DIR_NORTH);
    assert(Plan(MAP_HEADER_POKEMON_LEAGUE, 12, 4, 0, FALSE, FALSE, TRUE, 6).actors[0].effect == LOCAL_SIGH);
    LocalScene first = Plan(MAP_HEADER_HEARTHOME_CITY, 12, 4, 0, FALSE, FALSE, TRUE, 2.5f);
    LocalScene second = Plan(MAP_HEADER_HEARTHOME_CITY, 12, 4, 0, FALSE, FALSE, TRUE, 6.5f);
    assert(first.actors[2].effect == LOCAL_STARS && second.actors[3].effect == LOCAL_STARS);
    assert(first.actors[3].effect == LOCAL_NONE && second.actors[2].effect == LOCAL_NONE);
    assert(At(MAP_HEADER_SOLACEON_TOWN, 12).actors[1].species == SPECIES_PONYTA);
    assert(At(MAP_HEADER_SOLACEON_TOWN, 16).actors[1].species == SPECIES_TOGEPI);
    assert(At(MAP_HEADER_SUNYSHORE_CITY, 18).actors[0].graphics == OBJ_EVENT_GFX_GENTLEMAN);
    assert(!At(MAP_HEADER_SUNYSHORE_CITY, 20).count);
    assert(!At(MAP_HEADER_JUBILIFE_CITY_POKECENTER_1F, 12).count);
    LocalScene riders = At(MAP_HEADER_ROUTE_206, 12);
    LocalScene later = Plan(MAP_HEADER_ROUTE_206, 12, 4, 0, FALSE, FALSE, TRUE, 4);
    assert(riders.actors[1].z > riders.actors[0].z && later.actors[1].z == later.actors[0].z);
    LocalScene thunder = Plan(MAP_HEADER_VALLEY_WINDWORKS_OUTSIDE, 12, 7, OVERWORLD_WEATHER_HEAVY_RAIN, TRUE, FALSE, TRUE, 1);
    assert(thunder.count == 3 && thunder.actors[0].species == SPECIES_SHINX);
    assert(At(MAP_HEADER_VALLEY_WINDWORKS_OUTSIDE, 12).actors[0].species == SPECIES_DRIFLOON);
    LocalScene frogs = Plan(MAP_HEADER_PASTORIA_CITY, 12, 7, 0, FALSE, TRUE, TRUE, 1);
    assert(frogs.count == 5 && frogs.actors[4].species == SPECIES_CROAGUNK);
    assert(At(MAP_HEADER_PASTORIA_CITY, 12).count == 2);
    assert(!Plan(MAP_HEADER_PASTORIA_CITY, 12, 7, OVERWORLD_WEATHER_HEAVY_RAIN, FALSE, TRUE, TRUE, 1).count);
    LocalScene shelter = Plan(MAP_HEADER_SNOWPOINT_CITY, 12, 1, OVERWORLD_WEATHER_BLIZZARD, FALSE, FALSE, TRUE, 1);
    assert(shelter.count == 2 && shelter.actors[1].species == SPECIES_SNORUNT);
    assert(At(MAP_HEADER_SNOWPOINT_CITY, 12).actors[0].graphics == OBJ_EVENT_GFX_SCHOOL_KID_M);
    assert(!At(MAP_HEADER_SANDGEM_TOWN, 6).count);
    assert(At(MAP_HEADER_SANDGEM_TOWN, 7).actors[2].species == SPECIES_TURTWIG);
    assert(At(MAP_HEADER_SANDGEM_TOWN, 19).count && !At(MAP_HEADER_SANDGEM_TOWN, 20).count);
    assert(!Plan(MAP_HEADER_SANDGEM_TOWN, 12, 4, OVERWORLD_WEATHER_HEAVY_RAIN, FALSE, FALSE, TRUE, 1).count);
    assert(At(MAP_HEADER_ROUTE_209, 5).actors[0].effect == LOCAL_BEACON);
    assert(At(MAP_HEADER_ROUTE_209, 6).actors[0].graphics == OBJ_EVENT_GFX_EXPERT_F);
    assert(At(MAP_HEADER_ROUTE_209, 19).actors[0].effect == LOCAL_BEACON);
    assert(At(MAP_HEADER_SPRING_PATH, 0).count && At(MAP_HEADER_FLOWER_PARADISE, 0).count);
}

static void WithoutSprites(void)
{
    assert(Plan(MAP_HEADER_TWINLEAF_TOWN, 12, 4, 0, FALSE, FALSE, FALSE, 1).count == 4);
    LocalScene mine = Plan(MAP_HEADER_OREBURGH_CITY, 12, 4, 0, FALSE, FALSE, FALSE, 1);
    assert(mine.actors[1].graphics == OBJ_EVENT_GFX_WORKER && mine.actors[1].effect == LOCAL_CRATE);
    assert(!Plan(MAP_HEADER_HEARTHOME_CITY, 12, 4, 0, FALSE, FALSE, FALSE, 1).count);
    assert(!Plan(MAP_HEADER_ROUTE_201, 7, 4, 0, FALSE, FALSE, FALSE, 1).count);
    assert(Plan(MAP_HEADER_ETERNA_FOREST, 21, 4, 0, FALSE, FALSE, FALSE, 1).actors[0].effect == LOCAL_EYES);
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

// Print distinct ground and water tiles for the terrain check.
static void CheckVariants(int map, int hour, int weather, BOOL afterRain, BOOL sprites)
{
    static u16 tiles[1024][1024];
    int distinct = 0;
    int seen = 0;
    for (int tick = 0; tick < 30 * 30; tick++) {
        LocalScene scenes[3];
        for (int v = 0; v < 3; v++) {
            LocalConditions now = { hour, 4, weather, FALSE, afterRain, sprites, v };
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
                BOOL water = a->effect == LOCAL_WAKE || map == MAP_HEADER_ROUTE_230;
                if (!water && (a->lift > 8 || (!a->species && !a->graphics) || a->species == SPECIES_WINGULL || a->species == SPECIES_PELIPPER)) {
                    continue;
                }
                int id = map * 2 + water;
                if (tiles[x][z] != id) {
                    tiles[x][z] = id;
                    printf("%d %d %d %d\n", map, x, z, water);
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

static void CheckPaths(int map, int hour, int weather, BOOL afterRain)
{
    CheckVariants(map, hour, weather, afterRain, TRUE);
    CheckVariants(map, hour, weather, afterRain, FALSE);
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
                printf("%d %d %d %d\n", map, x, z, water);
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
    assert(argc > 1);
    for (int i = 1; i < argc; i++) {
        int map = atoi(argv[i]);
        Calendar(map);
        CheckPaths(map, map == MAP_HEADER_ROUTE_201 ? 7 : 12, OVERWORLD_WEATHER_CLEAR, FALSE);
    }
    CheckPaths(MAP_HEADER_JUBILIFE_CITY, 18, OVERWORLD_WEATHER_CLEAR, FALSE);
    CheckPaths(MAP_HEADER_OREBURGH_CITY, 17, OVERWORLD_WEATHER_CLEAR, FALSE);
    CheckPaths(MAP_HEADER_SOLACEON_TOWN, 15, OVERWORLD_WEATHER_CLEAR, FALSE);
    CheckPaths(MAP_HEADER_SUNYSHORE_CITY, 18, OVERWORLD_WEATHER_CLEAR, FALSE);
    CheckPaths(MAP_HEADER_VALLEY_WINDWORKS_OUTSIDE, 12, OVERWORLD_WEATHER_THUNDERSTORM, FALSE);
    CheckPaths(MAP_HEADER_SNOWPOINT_CITY, 12, OVERWORLD_WEATHER_BLIZZARD, FALSE);
    CheckPaths(MAP_HEADER_PASTORIA_CITY, 12, OVERWORLD_WEATHER_CLOUDY, TRUE);
    CheckPaths(MAP_HEADER_ETERNA_FOREST, 22, OVERWORLD_WEATHER_23, FALSE);
    CheckPaths(MAP_HEADER_ROUTE_209, 23, OVERWORLD_WEATHER_CLEAR, FALSE);
    CheckPaths(MAP_HEADER_ROUTE_210_NORTH, 12, OVERWORLD_WEATHER_FOG, FALSE);
    CheckPaths(MAP_HEADER_ROUTE_217, 12, OVERWORLD_WEATHER_BLIZZARD, FALSE);
    CheckPaths(MAP_HEADER_ROUTE_228, 12, OVERWORLD_WEATHER_SANDSTORM, FALSE);
    return 0;
}
