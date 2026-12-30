#include "local_scene_motion.h"

// Each place sees all three variations in a different order. The first is fixed
// per group so no two adjacent dates repeat, even across a group boundary.
int LocalScenes_DailyVariant(int map, int day)
{
    u32 key = (u32)map * 0x9e3779b9u;
    u32 date = day + (key >> 16);
    u32 group = date / 3;
    int offset = date % 3;
    if (offset && ((group * 0x9e3779b9u + key) >> 31)) {
        offset = 3 - offset;
    }
    return ((key >> 8) + offset) % 3;
}

static LocalSceneActor *Prop(LocalScene *scene, int effect, float x, float z, float lift)
{
    LocalSceneActor *a = AddActor(scene, 0, x, z, DIR_SOUTH);
    a->effect = effect;
    a->lift = lift;
    return a;
}

static void Windworks(LocalScene *scene, LocalConditions now, float t)
{
    if (now.stormSoon || now.weather == OVERWORLD_WEATHER_THUNDERSTORM) {
        scene->name = "storm gathering";
        static const int species[] = { SPECIES_SHINX, SPECIES_PACHIRISU, SPECIES_ELEKID };
        static const int steps[] = { 4, 7, 6 };
        for (int i = 0; i < 3; i++) {
            float age = t - i * 0.55f;
            LocalSceneActor *a = Pokemon(scene, species[(i + now.variant) % 3], 235, 654 + 2 * i, DIR_EAST, age);
            WalkBothWays(a, steps[i], 0, age + 1, 2.5f, 4);
            if (Cycle(age + 1, 13) > 3 && Cycle(age + 1, 13) < 6) {
                a->effect = LOCAL_SPARKS;
                a->lift = 5 * Hop(age, 1, 0.4f);
            }
        }
    } else if (now.hour >= 6 && now.hour < 21 && now.weather != OVERWORLD_WEATHER_HEAVY_RAIN) {
        scene->name = "drifting";
        // High over the grass, well clear of the Friday encounter.
        float drift = t * CIRCLE / (24 - 3 * now.variant);
        LocalSceneActor *a = Pokemon(scene, SPECIES_DRIFLOON, 236 + 6 * sinf(drift), 661 + cosf(drift), cosf(drift) > 0 ? DIR_EAST : DIR_WEST, t);
        a->lift = 69 + 7 * sinf(t * 1.6f);
        if (now.variant == 1) {
            Pokemon(scene, SPECIES_DRIFLOON, a->x - 2, a->z + 1, a->dir, t + 0.5f)->lift = a->lift + 9;
        }
    }
}

static void Forest(LocalScene *scene, LocalConditions now, float t)
{
    if (now.hour >= 20 || now.hour < 5) {
        scene->name = "watchers";
        for (int i = 0; i < 3; i++) {
            float age = Cycle(t + i * (2 + now.variant * 0.4f), 8);
            if (age < 5 && (age < 2 || age > 2.2f)) {
                LocalSceneActor *eyes = AddActor(scene, 0, i == 0 ? 21 : 26 + 2 * i, i == 0 ? 79 : 82, DIR_SOUTH);
                eyes->lift = 26 + i * 4;
                eyes->effect = LOCAL_EYES;
            }
        }
    } else if (now.sprites) {
        scene->name = "forest play";
        LocalSceneActor *bug = Pokemon(scene, now.variant == 1 ? SPECIES_CATERPIE : SPECIES_WURMPLE, 30.5f, 82, DIR_NORTH, t);
        bug->lift = 34 * Shuttle(t, 3, 3);
        bug->dir = Cycle(t, 12) < 6 ? DIR_NORTH : DIR_SOUTH;
        for (int i = 0; i < 2; i++) {
            LocalSceneActor *a = Pokemon(scene, SPECIES_BUNEARY, 22, 78 + i * 2, i ? DIR_NORTH : DIR_SOUTH, t);
            WalkBothWays(a, 4, 0, t + i * (now.variant == 2 ? 4 : 0.4f), 2, 2);
            a->lift = 6 * Hop(t - i * 0.45f, 1.4f, 0.5f);
        }
    }
}

static void Solar(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "solar";
    int pair[] = {
        now.variant == 2 ? SPECIES_PACHIRISU : SPECIES_SHINX,
        now.variant == 1 ? SPECIES_ELEKID : SPECIES_PIKACHU,
    };
    for (int i = 0; i < 2; i++) {
        LocalSceneActor *a = Pokemon(scene, pair[i], 854 + 2 * i, 785, DIR_WEST, t);
        a->frame = 0;
        a->dip = 2 + sinf(t * 2 + i);
        if (Cycle(t + i, 7) < 1) {
            a->effect = LOCAL_SPARKS;
        }
    }
}

static void Shoal(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "leaping shoal";
    int fish = Pick(now, SPECIES_FINNEON, SPECIES_REMORAID, SPECIES_MAGIKARP);
    for (int i = 0; i < 2 + now.variant; i++) {
        float age = t - i * 0.45f;
        int x = 848 + i;
        float z = 675 + Shuttle(age, 4.5f, 1) * 9;
        if (now.sprites) {
            LocalSceneActor *a = Pokemon(scene, fish, x, 675, DIR_SOUTH, age);
            a->effect = LOCAL_WAKE;
            a->lift = 1 + sinf(5 * age);
            WalkBothWays(a, 0, 9, age, 4.5f, 1);
            a->lift += (9 + i * 2) * Hop(age, 2.75f, 0.86f);
        } else {
            Prop(scene, LOCAL_WAKE, x, z, 0);
        }
    }
}

static void SeaBreeze(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "island tailwind";
    int species = Pick(now, SPECIES_SKIPLOOM, SPECIES_HOPPIP, SPECIES_WINGULL);
    for (int i = 0; i < 4; i++) {
        float age = t - (0.5f + 0.3f * now.variant) * i;
        float height = 28 + 8 * sinf(age * 2);
        float x = 700 + 9 * Shuttle(age, 4.5f, 1);
        if (now.sprites) {
            int dir = Cycle(age, 11) < 5.5f ? DIR_EAST : DIR_WEST;
            Pokemon(scene, species, x, 434 + i, dir, age * 2)->lift = height;
        } else {
            Prop(scene, LOCAL_PETALS, x, 434 + i, height);
        }
    }
}

static void SpringPath(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "phantom procession";
    int ghost = Pick(now, SPECIES_DUSKULL, SPECIES_MISDREAVUS, SPECIES_GASTLY);
    for (int i = 0; i < 3; i++) {
        float age = t - i * (1 + now.variant * 0.35f);
        float x = 752 + 9 * Shuttle(age, 5.5f, 1);
        float height = 13 + 6 * sinf(age * 2);
        if (!i && now.sprites) {
            Pokemon(scene, ghost, x, 714, Cycle(age, 13) < 6.5f ? DIR_EAST : DIR_WEST, t)->lift = height;
        } else {
            Prop(scene, LOCAL_BEACON, x, 715, height);
        }
    }
}

static void Seabreak(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "petal trail";
    for (int i = 0; i < 3; i++) {
        float age = t - i * 0.8f;
        float z = 475 - Shuttle(age, 5, 1) * 11;
        Prop(scene, LOCAL_PETALS, 910 + i, z, 3 + now.variant * 3);
    }
    if (now.sprites) {
        int species = Pick(now, SPECIES_COMBEE, SPECIES_BEAUTIFLY, SPECIES_HOPPIP);
        LocalSceneActor *a = Pokemon(scene, species, 911, 475, DIR_SOUTH, t * 2);
        WalkBothWays(a, 0, -11, t + 1, 5, 1);
        a->lift = 11 + 4 * sinf(3 * t);
    }
}

// These islands stay uninhabited. Keep the paths clear of the scripted encounters.
static void Island(LocalScene *scene, LocalConditions now, float t, int map)
{
    if (map == MAP_HEADER_FLOWER_PARADISE) {
        scene->name = "flower dance";
        for (int i = 0; i < 3 + now.variant; i++) {
            float angle = t + CIRCLE * i / (3 + now.variant);
            float x = 911 + 3 * cosf(angle), z = 207 + sinf(angle);
            if (now.sprites) {
                Pokemon(scene, SPECIES_BEAUTIFLY, x, z, sinf(angle) > 0 ? DIR_WEST : DIR_EAST, t * 2)->lift = 7 + 4 * sinf(2 * angle);
            } else {
                Prop(scene, LOCAL_PETALS, x, z, 3);
            }
        }
        return;
    }
    BOOL full = map == MAP_HEADER_FULLMOON_ISLAND;
    scene->name = full ? "dream lights" : "restless shadows";
    for (int i = 0; i < 2 + now.variant; i++) {
        float age = t + 2 * i;
        float x = (full ? 50 : 137) + i * 1.6f;
        if (full) {
            Prop(scene, LOCAL_BEACON, x + 0.4f * sinf(age), 272, 13 + 6 * sinf(2 * age));
        } else if (Cycle(age, 6) < 3.8f) {
            Prop(scene, LOCAL_EYES, x, 271, 11 + 4 * cosf(age));
        }
    }
}

void LocalScenes_Plan(LocalScene *scene, int map, LocalConditions now, float seconds)
{
    scene->count = 0;
    scene->event = 0;
    scene->name = NULL;
    BOOL severe = now.weather == OVERWORLD_WEATHER_HEAVY_RAIN || now.weather == OVERWORLD_WEATHER_THUNDERSTORM
        || now.weather == OVERWORLD_WEATHER_HEAVY_SNOW || now.weather == OVERWORLD_WEATHER_BLIZZARD || now.weather == OVERWORLD_WEATHER_HAILING;
    if (map == MAP_HEADER_VALLEY_WINDWORKS_OUTSIDE) {
        if (now.sprites) {
            Windworks(scene, now, seconds);
        }
        return;
    }
    if (map == MAP_HEADER_ETERNA_FOREST) {
        Forest(scene, now, seconds);
        return;
    }
    if (severe) {
        return;
    }

    BOOL day = now.hour >= 7 && now.hour < 20;
    switch (map) {
    case MAP_HEADER_SUNYSHORE_CITY:
        if (now.sprites && now.hour >= 7 && now.hour < 17) {
            Solar(scene, now, seconds);
        }
        break;
    case MAP_HEADER_ROUTE_223:
        if (day) {
            Shoal(scene, now, seconds);
        }
        break;
    case MAP_HEADER_ROUTE_230:
        if (day) {
            SeaBreeze(scene, now, seconds);
        }
        break;
    case MAP_HEADER_SEABREAK_PATH:
        if (day) {
            Seabreak(scene, now, seconds);
        }
        break;
    case MAP_HEADER_SPRING_PATH:
        SpringPath(scene, now, seconds);
        break;
    case MAP_HEADER_FULLMOON_ISLAND:
    case MAP_HEADER_NEWMOON_ISLAND:
    case MAP_HEADER_FLOWER_PARADISE:
        Island(scene, now, seconds, map);
        break;
    }
}
