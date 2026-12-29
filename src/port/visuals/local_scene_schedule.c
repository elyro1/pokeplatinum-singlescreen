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

static void Twinleaf(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "neighbours";
    float talk = Cycle(t, 7);
    AddActor(scene, OBJ_EVENT_GFX_MIDDLE_AGED_WOMAN, 115, 877, DIR_EAST)->dip = 2 * Hop(t, 7, 0.6f);
    AddActor(scene, now.variant == 1 ? OBJ_EVENT_GFX_POKEFAN_M : OBJ_EVENT_GFX_POKEFAN_F, 117, 877, talk > 5 ? DIR_SOUTH : DIR_WEST)->dip = 2 * Hop(t - 2, 7, 0.6f);
    // The children catch up while the bird lands, then it lifts off again.
    float run = Cycle(t, 8);
    for (int i = 0; i < 3; i++) {
        if (i == 0 && !now.sprites) {
            continue;
        }
        LocalSceneActor *a = i == 0 ? Pokemon(scene, SPECIES_STARLY, 104, 878, DIR_EAST, t * 3)
                                    : AddActor(scene, i == 1 ? OBJ_EVENT_GFX_YOUNGSTER : (now.variant == 2 ? OBJ_EVENT_GFX_SCHOOL_KID_F : OBJ_EVENT_GFX_LASS), 104, 878, DIR_EAST);
        float start = 0.4f * i;
        Circuit(a, 5, 2, 2 * fminf(7, fmaxf(0, run - start)) + 4 - 1.8f * i);
        if (i == 0) {
            a->lift = 9 * Hop(run, 8, 5);
        } else if (run < start || run >= start + 7) {
            a->frame = 0;
        }
    }
}

static void Crossing(LocalScene *scene, int variant, float t)
{
    scene->name = "crossing";
    // A parent waits in the grass while the last youngster catches up.
    for (int i = 0; i < 3; i++) {
        float age = Cycle(t - i * (0.7f + variant * 0.32f) + 2 + (variant == 1 ? 8 : 0), 16);
        LocalSceneActor *a = Pokemon(scene, (i || variant == 2) ? SPECIES_BIDOOF : SPECIES_BIBAREL, 139, 849, DIR_SOUTH, age);
        float progress = Shuttle(age, 4, 4);
        a->x += i * 1.1f + 0.3f * sinf(CIRCLE * age / 16);
        a->z += 8 * progress;
        a->dir = progress == 0 || progress == 1 ? (i ? DIR_WEST : DIR_EAST) : (age < 8 ? DIR_SOUTH : DIR_NORTH);
    }
}

static void Jubilife(LocalScene *scene, LocalConditions now, float t)
{
    if (now.hour < 10 || now.hour >= 17) {
        BOOL evening = now.hour >= 17;
        scene->name = evening ? "crowd" : "commuters";
        static const int people[] = { OBJ_EVENT_GFX_GENTLEMAN, OBJ_EVENT_GFX_REPORTER, OBJ_EVENT_GFX_SCIENTIST_M, OBJ_EVENT_GFX_LADY, OBJ_EVENT_GFX_SCHOOL_KID_M, OBJ_EVENT_GFX_SCHOOL_KID_F };
        for (int i = 0; i < (evening ? 6 : 4); i++) {
            LocalSceneActor *a = AddActor(scene, people[(i + 2 * now.variant) % NELEMS(people)], 161, 758, DIR_SOUTH);
            Circuit(a, 20, 2, t * (evening ? 2 : 3.5f) + 10 - 3 * i - (i >= 3 ? 10 : 0));
        }
    } else {
        scene->name = "showcase";
        float turn = Cycle(t, 6);
        int trainer = Pick(now, OBJ_EVENT_GFX_ACE_TRAINER_F, OBJ_EVENT_GFX_ACE_TRAINER_M, OBJ_EVENT_GFX_POKEFAN_F);
        AddActor(scene, trainer, 170, 759, DIR_EAST)->dip = Hop(t, 6, 0.6f) * 3;
        AddActor(scene, OBJ_EVENT_GFX_SCHOOL_KID_M, 175, 759, DIR_WEST)->lift = Hop(t - 3, 6, 0.4f) * 4;
        if (now.sprites) {
            static const int partners[] = { SPECIES_PACHIRISU, SPECIES_SHINX, SPECIES_PIKACHU };
            LocalSceneActor *a = Pokemon(scene, partners[now.variant], 172, 759, turn < 4 ? DIR_EAST : DIR_WEST, t);
            a->lift = 8 * Hop(t - 1, 6, 0.6f) + 5 * Hop(t - 2, 6, 0.5f);
            if (turn > 1 && turn < 2.6f) {
                a->effect = LOCAL_SPARKS;
            }
        }
    }
}

static void Oreburgh(LocalScene *scene, LocalConditions now, float t)
{
    if (now.hour < 9 || now.hour >= 17 || now.hour == 13) {
        scene->name = "shift";
        for (int i = 0; i < 3 + now.variant; i++) {
            LocalSceneActor *a = AddActor(scene, OBJ_EVENT_GFX_WORKER, 302, 760, DIR_SOUTH);
            Circuit(a, 2, 24, t * 2.7f + 12 - i * 2.2f + (i == 2 ? 28 : 0));
        }
    } else {
        scene->name = "haul";
        AddActor(scene, OBJ_EVENT_GFX_WORKER, 303 + now.variant, 783, DIR_NORTH)->dip = 2 * Hop(t - 3, 10, 0.8f);
        LocalSceneActor *a = now.sprites ? Pokemon(scene, SPECIES_MACHOP, 297, 781, DIR_EAST, t)
                                         : AddActor(scene, OBJ_EVENT_GFX_WORKER, 297, 781, DIR_EAST);
        WalkBothWays(a, 8, 0, t, 3, 2);
        float phase = Cycle(t, 10);
        a->dip = 3 * (Hop(t - 3, 10, 0.8f) + Hop(t - 9, 10, 0.8f));
        if (phase < 3.4f || phase > 9.4f) {
            a->effect = LOCAL_CRATE;
        }
    }
}

static void Floaroma(LocalScene *scene, LocalConditions now, float t)
{
    BOOL spring = now.month >= 3 && now.month <= 5;
    scene->name = spring ? "flower gathering" : "garden";
    LocalSceneActor *gardener = AddActor(scene, Pick(now, OBJ_EVENT_GFX_POKEMON_BREEDER_F, OBJ_EVENT_GFX_POKEMON_BREEDER_M, OBJ_EVENT_GFX_EXPERT_F), 174, 654, DIR_NORTH);
    WalkBothWays(gardener, 2, 0, t, 1, 3);
    if (Cycle(t, 4) > 1) {
        gardener->dip = 3 * Hop(t - 1, 4, 2);
        gardener->effect = LOCAL_DROPS;
    }
    if (spring) {
        AddActor(scene, OBJ_EVENT_GFX_SOCIALITE, 178, 653, DIR_EAST)->dip = 2 * Hop(t, 5, 1);
        AddActor(scene, OBJ_EVENT_GFX_LASS, 180, 653, Cycle(t, 5) > 3 ? DIR_NORTH : DIR_WEST);
    }
    for (int i = 0; now.sprites && i < (spring ? 3 : 2); i++) {
        float age = t + i * (now.variant == 2 ? 0.25f : 1.7f);
        float flight = Shuttle(age, 2.5f, 1.5f);
        LocalSceneActor *bee = Pokemon(scene, SPECIES_COMBEE, 174 + flight * 2, 649 + 1.7f * i, Cycle(age, 8) < 4 ? DIR_EAST : DIR_WEST, age * 3);
        bee->lift = 3 + 9 * sinf(flight * CIRCLE / 2) + sinf(age * 5);
    }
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

static void Cyclists(LocalScene *scene, int variant, float t)
{
    scene->name = "cycling";
    // The rider in the passing lane starts behind and reaches the rest stop first.
    for (int i = 0; i < 3; i++) {
        float age = Cycle(t + 2.6f - i * 0.55f, 17);
        float trip = i == (1 + variant) % 3 ? 4.4f : 6;
        LocalSceneActor *a = AddActor(scene, i == (1 + variant) % 3 ? OBJ_EVENT_GFX_CYCLIST_F : OBJ_EVENT_GFX_CYCLIST_M, 300 + i, 602, DIR_EAST);
        WalkBothWays(a, 0, 34, age, trip, 8.5f - trip);
        if (a->dir == DIR_EAST && i == 2) {
            a->dir = DIR_WEST;
        }
    }
}

static void Contest(LocalScene *scene, int variant, float t)
{
    scene->name = "rehearsal";
    float beat = Cycle(t, 8);
    AddActor(scene, OBJ_EVENT_GFX_IDOL, 477, 695, DIR_EAST)->dip = 3 * Hop(t, 8, 1);
    AddActor(scene, OBJ_EVENT_GFX_BEAUTY, 481, 695, DIR_WEST)->dip = 3 * Hop(t - 4, 8, 1);
    static const int spin[] = { DIR_SOUTH, DIR_WEST, DIR_NORTH, DIR_EAST };
    for (int i = 0; i < 2; i++) {
        float solo = Cycle(beat - 4 * i, 8);
        static const int acts[][2] = { { SPECIES_MIME_JR, SPECIES_BUNEARY }, { SPECIES_PIPLUP, SPECIES_SKITTY }, { SPECIES_CLEFAIRY, SPECIES_CHATOT } };
        LocalSceneActor *a = Pokemon(scene, acts[variant][i], 478 + 2 * i, 694, DIR_SOUTH, t);
        if (solo < 2) {
            a->dir = spin[(int)(solo * 4) % 4];
        } else if (solo < 3.5f) {
            a->lift = 10 * Hop(solo - 2, 2, 0.8f);
            a->effect = LOCAL_STARS;
        } else {
            a->dip = 3 * Hop(solo - 3.5f, 8, 0.5f);
        }
    }
}

static void Ranch(LocalScene *scene, LocalConditions now, float t)
{
    BOOL hatchlings = now.hour >= 14;
    scene->name = hatchlings ? "hatchlings" : "herd";
    for (int i = 0; i < (now.variant == 1 ? 3 : 4); i++) {
        int species = hatchlings ? (i == 2 ? SPECIES_PICHU : (now.variant == 2 ? SPECIES_CLEFFA : SPECIES_TOGEPI)) : SPECIES_PONYTA;
        LocalSceneActor *a = i ? Pokemon(scene, species, 552, 647, DIR_EAST, t - i * 0.4f)
                               : AddActor(scene, hatchlings ? OBJ_EVENT_GFX_POKEMON_BREEDER_F : (now.variant == 2 ? OBJ_EVENT_GFX_COWGIRL : OBJ_EVENT_GFX_RANCHER), 552, 647, DIR_EAST);
        Circuit(a, 8, 3, (hatchlings ? 1.6f : 3.2f) * t + 6 - i * (hatchlings ? 1.6f : 2.2f));
        if (i && hatchlings) {
            a->lift = 3 * Hop(t - i * 0.4f, 1.6f, 0.35f);
        }
    }
}

static void Pastoria(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = now.afterRain ? "croagunk" : "marsh lookout";
    if (now.hour >= 8 && now.hour < 19) {
        static const int children[] = { OBJ_EVENT_GFX_BUG_CATCHER, OBJ_EVENT_GFX_YOUNGSTER, OBJ_EVENT_GFX_LASS };
        AddActor(scene, children[now.variant], 614, 815, DIR_WEST)->dip = 2 * Hop(t, 5, 1);
    }
    if (!now.sprites) {
        return;
    }
    for (int i = 0; i < (now.afterRain ? 4 - now.variant : 1); i++) {
        float age = t - i * 0.55f;
        LocalSceneActor *a = Pokemon(scene, SPECIES_CROAGUNK, 610 + (i % 2) * 2, 813 + i / 2 * 2, i % 2 ? DIR_WEST : DIR_EAST, age);
        float jump = Shuttle(age, 0.6f, 3);
        a->z -= (i < 2 ? 1 : -1) * jump;
        a->lift = 5 * Hop(age, 3.6f, 0.6f);
        if (jump > 0 && jump < 1) {
            a->effect = LOCAL_DROPS;
        }
    }
}

static void Canalave(LocalScene *scene, LocalConditions now, float t)
{
    scene->name = "docks";
    LocalSceneActor *sailor = AddActor(scene, OBJ_EVENT_GFX_SAILOR, 38, 750, DIR_EAST);
    WalkBothWays(sailor, 6, 0, t, 3, 2);
    float phase = Cycle(t, 10);
    if (phase < 3.4f || phase > 9.4f) {
        sailor->effect = LOCAL_CRATE;
    }
    sailor->dip = 3 * Hop(t - 3, 10, 0.8f);
    AddActor(scene, OBJ_EVENT_GFX_FISHERMAN, 42, 743, DIR_EAST)->dip = 2 * Hop(t, 6 - now.variant, 1);
    for (int i = 0; now.sprites && i < (now.variant == 1 ? 1 : 2); i++) {
        float angle = t * 1.4f + i * CIRCLE / 2;
        LocalSceneActor *a = Pokemon(scene, now.variant == 2 && i == 0 ? SPECIES_PELIPPER : SPECIES_WINGULL, 44 + 2 * cosf(angle), 744 + 1.5f * sinf(angle), sinf(angle) > 0 ? DIR_WEST : DIR_EAST, t * 2 + i);
        a->lift = 14 + 5 * sinf(angle * 2);
    }
}

static void Snowpoint(LocalScene *scene, LocalConditions now, float t)
{
    if (now.weather == OVERWORLD_WEATHER_BLIZZARD || now.weather == OVERWORLD_WEATHER_HEAVY_SNOW || now.weather == OVERWORLD_WEATHER_HAILING) {
        if (now.sprites) {
            scene->name = "shelter";
            int pair[] = {
                now.variant == 1 ? SPECIES_SNOVER : SPECIES_SWINUB,
                now.variant == 2 ? SPECIES_SNEASEL : SPECIES_SNORUNT,
            };
            for (int i = 0; i < 2; i++) {
                LocalSceneActor *a = Pokemon(scene, pair[i], 370 + i, 227, DIR_SOUTH, t);
                a->dip = 2 + sinf(3 * t + i);
            }
        }
    } else if (now.hour >= 8 && now.hour < 19) {
        scene->name = "snowballs";
        int pair[] = {
            now.variant == 2 ? OBJ_EVENT_GFX_YOUNGSTER : OBJ_EVENT_GFX_SCHOOL_KID_M,
            now.variant == 1 ? OBJ_EVENT_GFX_LASS : OBJ_EVENT_GFX_SCHOOL_KID_F,
        };
        for (int i = 0; i < 2; i++) {
            LocalSceneActor *a = AddActor(scene, pair[i], 363 + 7 * i, 225, i ? DIR_WEST : DIR_EAST);
            a->dip = 4 * Hop(t - i * 3, 6, 0.8f);
            a->lift = 5 * Hop(t - i * 3 - 4.5f, 6, 0.6f);
        }
        float arc = Cycle(t, 3) - 0.8f;
        if (arc > 0 && arc < 1) {
            LocalSceneActor *ball = AddActor(scene, 0, 363 + 7 * (Cycle(t, 6) < 3 ? arc : 1 - arc), 225, DIR_SOUTH);
            ball->lift = 10 + 16 * sinf(arc * CIRCLE / 2);
            ball->effect = LOCAL_SNOWBALL;
        }
    }
}

static void Sunyshore(LocalScene *scene, LocalConditions now, float t)
{
    if (now.hour >= 17 && now.hour < 20) {
        scene->name = "sunset";
        int pair[] = {
            now.variant == 2 ? OBJ_EVENT_GFX_RICH_BOY : OBJ_EVENT_GFX_GENTLEMAN,
            now.variant == 1 ? OBJ_EVENT_GFX_SOCIALITE : OBJ_EVENT_GFX_LADY,
        };
        for (int i = 0; i < 2; i++) {
            LocalSceneActor *a = AddActor(scene, pair[i], 879 + 2 * i, 792, DIR_WEST);
            if (Cycle(t - i, 10) < 2) {
                a->dir = i ? DIR_WEST : DIR_EAST;
                a->dip = 2 * Hop(t - i, 10, 1);
            }
        }
    } else if (now.sprites && now.hour >= 7 && now.hour < 17) {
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
}

static void League(LocalScene *scene, int variant, float t)
{
    scene->name = "challengers";
    int pair[] = {
        variant == 1 ? OBJ_EVENT_GFX_BLACK_BELT : OBJ_EVENT_GFX_ACE_TRAINER_M,
        variant == 2 ? OBJ_EVENT_GFX_BATTLE_GIRL : OBJ_EVENT_GFX_ACE_TRAINER_F,
    };
    for (int i = 0; i < 2; i++) {
        float age = Cycle(t + i * 8 + 2, 16);
        int side = i ? 1 : -1;
        LocalSceneActor *a = AddActor(scene, pair[i], 847 + side * 6, 562, DIR_NORTH);
        WalkBothWays(a, -side * 5, 0, age, 2, 6);
        if (age >= 6 && age < 10) {
            a->dip = 3 * sinf((age - 6) * CIRCLE / 8);
            a->effect = LOCAL_SIGH;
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
    BOOL day = now.hour >= 8 && now.hour < 19 && !severe;
    switch (map) {
    case MAP_HEADER_TWINLEAF_TOWN:
        if (day) {
            Twinleaf(scene, now, seconds);
        }
        break;
    case MAP_HEADER_ROUTE_201:
        if (now.sprites && now.hour >= 5 && now.hour < 9 && !severe) {
            Crossing(scene, now.variant, seconds);
        }
        break;
    case MAP_HEADER_JUBILIFE_CITY:
        if (now.hour >= 6 && now.hour < 21 && !severe) {
            Jubilife(scene, now, seconds);
        }
        break;
    case MAP_HEADER_OREBURGH_CITY:
        if (now.hour >= 6 && now.hour < 20) {
            Oreburgh(scene, now, seconds);
        }
        break;
    case MAP_HEADER_FLOAROMA_TOWN:
        if (day) {
            Floaroma(scene, now, seconds);
        }
        break;
    case MAP_HEADER_VALLEY_WINDWORKS_OUTSIDE:
        if (now.sprites) {
            Windworks(scene, now, seconds);
        }
        break;
    case MAP_HEADER_ETERNA_FOREST:
        Forest(scene, now, seconds);
        break;
    case MAP_HEADER_ROUTE_206:
        if (now.hour >= 7 && now.hour < 20 && !severe) {
            Cyclists(scene, now.variant, seconds);
        }
        break;
    case MAP_HEADER_HEARTHOME_CITY:
        if (day && now.sprites) {
            Contest(scene, now.variant, seconds);
        }
        break;
    case MAP_HEADER_SOLACEON_TOWN:
        if (day && now.sprites) {
            Ranch(scene, now, seconds);
        }
        break;
    case MAP_HEADER_PASTORIA_CITY:
        if (!severe && (day || (now.sprites && now.afterRain))) {
            Pastoria(scene, now, seconds);
        }
        break;
    case MAP_HEADER_CANALAVE_CITY:
        if (now.hour >= 6 && now.hour < 19 && !severe) {
            Canalave(scene, now, seconds);
        }
        break;
    case MAP_HEADER_SNOWPOINT_CITY:
        Snowpoint(scene, now, seconds);
        break;
    case MAP_HEADER_SUNYSHORE_CITY:
        if (!severe) {
            Sunyshore(scene, now, seconds);
        }
        break;
    case MAP_HEADER_POKEMON_LEAGUE:
        if (now.hour >= 7 && now.hour < 21 && !severe) {
            League(scene, now.variant, seconds);
        }
        break;
    default:
        if (!severe || map == MAP_HEADER_ROUTE_216 || map == MAP_HEADER_ROUTE_217 || map == MAP_HEADER_ACUITY_LAKEFRONT) {
            LocalScenes_PlanPlaces(scene, map, now, seconds);
        }
        break;
    }
}
