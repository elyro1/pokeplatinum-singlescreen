#include "port/visuals/rare_events.h"

#include "local_scene_motion.h"

_Static_assert(RARE_END - 1 <= 16, "Expand the discovery mask in RunConfig");

// The field and the journal share one calendar. No rolls on map entry.
const RareSighting gRareSightings[RARE_END] = {
    [RARE_MOON] = { "Clefairy moon dance", "Route 211 west, in the grass by the bridge on clear nights", MAP_HEADER_ROUTE_211_WEST, 20, 3, 30, 20 },
    [RARE_MIGRATION] = { "Staravia migration", "Route 202, north grass near Jubilife", MAP_HEADER_ROUTE_202, 5, 10, 6, 1 },
    [RARE_GIANT] = { "Sleeping Steelix", "Oreburgh Gate 1F, south of the main path", MAP_HEADER_OREBURGH_GATE_1F, 0, 24, 9, 3 },
    [RARE_REUNION] = { "A joyful reunion", "Floaroma Town, approach the lost little one", MAP_HEADER_FLOAROMA_TOWN, 9, 18, 7, 2 },
    [RARE_STRANDED] = { "Back to the sea", "Route 213, check the beach after heavy rain", MAP_HEADER_ROUTE_213, 6, 20, 1, 0 },
    [RARE_PROCESSION] = { "Midnight procession", "Route 209, outside the Lost Tower", MAP_HEADER_ROUTE_209, 23, 2, 5, 3 },
    [RARE_CAMP] = { "An abandoned camp", "Outside Eterna Forest, follow the tracks", MAP_HEADER_ETERNA_FOREST_OUTSIDE, 5, 17, 8, 0 },
    [RARE_FRENZY] = { "Feeding frenzy", "Route 222, watch the waves from the beach", MAP_HEADER_ROUTE_222, 14, 19, 6, 4 },
    [RARE_GUARDIAN] = { "The old guardian", "Route 207, west of the bike slope", MAP_HEADER_ROUTE_207, 16, 21, 7, 5 },
    [RARE_SHADOW] = { "Cresselia's shadow", "Verity Lakefront, clear skies by the lake entrance", MAP_HEADER_VERITY_LAKEFRONT, 3, 6, 11, 6 },
    [RARE_METEORS] = { "Meteor shower", "Route 201, east of Twinleaf on a clear night", MAP_HEADER_ROUTE_201, 20, 4, 8, 4 },
    [RARE_PARADE] = { "Breeders' parade", "Hearthome City, outside the Contest Hall", MAP_HEADER_HEARTHOME_CITY, 10, 16, 7, 0 },
};

// Measure from the last start so an overnight visit belongs to one window.
static int HoursUntil(const RareSighting *s, int day, int hour)
{
    int cycle = 24 * s->period;
    int age = ((day - s->offset) * 24 + hour - s->start + cycle) % cycle;
    int duration = s->end - s->start;
    if (duration < 0) {
        duration += 24;
    }
    return age < duration ? 0 : cycle - age;
}

int RareEvents_DaysAway(int event, int day, int hour)
{
    return (hour + HoursUntil(&gRareSightings[event], day, hour)) / 24;
}

BOOL RareEvents_NeedsSprites(int event)
{
    return event != RARE_CAMP && event != RARE_METEORS;
}

int RareEvents_Find(int map, int day, LocalConditions now)
{
    if (day < 0 || now.weather == OVERWORLD_WEATHER_THUNDERSTORM || now.weather == OVERWORLD_WEATHER_HEAVY_RAIN
        || now.weather == OVERWORLD_WEATHER_BLIZZARD || now.weather == OVERWORLD_WEATHER_HAILING) {
        return RARE_NONE;
    }
    for (int id = 1; id < RARE_END; id++) {
        const RareSighting *s = &gRareSightings[id];
        if (s->map != map || (!now.sprites && RareEvents_NeedsSprites(id)) || HoursUntil(s, day, now.hour)) {
            continue;
        }
        if (id == RARE_STRANDED && (!now.afterRain || now.weather == OVERWORLD_WEATHER_RAINING)) {
            continue;
        }
        if ((id == RARE_MOON || id == RARE_METEORS || id == RARE_SHADOW)
            && now.weather != OVERWORLD_WEATHER_CLEAR && now.weather != OVERWORLD_WEATHER_CLEAR_8 && now.weather != OVERWORLD_WEATHER_CLEAR_13) {
            continue;
        }
        return id;
    }
    return RARE_NONE;
}

static LocalSceneActor *Prop(LocalScene *scene, int effect, float x, float z, float lift)
{
    LocalSceneActor *a = AddActor(scene, 0, x, z, DIR_SOUTH);
    a->effect = effect;
    a->lift = lift;
    return a;
}

static void MoonDance(LocalScene *scene, float t)
{
    for (int i = 0; i < 5; i++) {
        float angle = CIRCLE * (i / 5.0f + t / 9);
        float x = cosf(angle), z = sinf(angle);
        int face = fabsf(x) > fabsf(z) ? (x > 0 ? DIR_WEST : DIR_EAST) : (z > 0 ? DIR_NORTH : DIR_SOUTH);
        LocalSceneActor *a = Pokemon(scene, SPECIES_CLEFAIRY, 358 + 2.5f * x, 530 + 1.8f * z, face, t);
        a->lift = 7 * Hop(t, 1.5f, 0.6f);
    }
    Prop(scene, LOCAL_STARS, 358, 530, 6 + 4 * sinf(t * 2));
}

static void Migration(LocalScene *scene, float t)
{
    // One flock, with the young following the leader in a V.
    for (int i = 0; i < 7; i++) {
        int rank = (i + 1) / 2;
        float age = Cycle(t - rank * 0.5f, 5);
        float z = 806 + (i % 2 ? 1 : -1) * rank * 0.64f;
        LocalSceneActor *a = Pokemon(scene, i ? SPECIES_STARLY : SPECIES_STARAVIA, 163 + age * 4, z, DIR_EAST, 2 * age);
        a->fade = fmaxf(0, 1 - 2 * fminf(age, 5 - age));
        a->lift = 14 + 2 * sinf(age * 5) + 32 * powf((age - 2.5f) / 2.5f, 4);
    }
}

static void Reunion(LocalScene *scene, float t, float approach)
{
    LocalSceneActor *pup = Pokemon(scene, SPECIES_SKITTY, 175, 654, DIR_EAST, t);
    LocalSceneActor *owner = AddActor(scene, OBJ_EVENT_GFX_LASS, 181, 654, DIR_WEST);
    if (approach < 0) {
        pup->dir = Cycle(t, 4) < 2 ? DIR_WEST : DIR_SOUTH;
        pup->effect = LOCAL_SIGH;
        owner->dir = Cycle(t, 3) < 1 ? DIR_NORTH : DIR_WEST;
    } else {
        Walk(pup, 5, 0, fminf(1, approach / 2));
        pup->lift = 5 * Hop(approach, approach < 2 ? 0.5f : 2, 0.45f);
        if (approach >= 2) {
            pup->effect = LOCAL_NOTE;
            owner->dip = 4 * Hop(approach, 2, 1);
        }
    }
}

static void Stranded(LocalScene *scene, float t, float approach)
{
    LocalSceneActor *fish = Pokemon(scene, SPECIES_FINNEON, 678, 836, DIR_SOUTH, t);
    if (approach < 0) {
        fish->lift = 3 * Hop(t, 1.4f, 0.35f);
        fish->effect = LOCAL_DROPS;
    } else if (approach < 1) {
        fish->z += 3 * approach;
        fish->lift = 16 * sinf(CIRCLE * approach / 2);
    } else {
        fish->z = 839 + Shuttle(approach - 1, 2, 1);
        fish->dir = DIR_NORTH;
        fish->lift = 6 * Hop(approach - 1, 3, 0.7f);
        fish->effect = LOCAL_WAKE;
    }
}

static void Procession(LocalScene *scene, float t)
{
    for (int i = 0; i < 5; i++) {
        float age = Cycle(t - 1.8f * i, 12);
        if (age >= 8) {
            continue;
        }
        LocalSceneActor *a = Pokemon(scene, i ? SPECIES_GASTLY : SPECIES_MISDREAVUS, 568 - age * 0.82f, 689 - age * 0.5f, DIR_NORTH, t);
        a->lift = 8 + 3 * sinf(age * 3);
        a->fade = fmaxf(0, fabsf(age - 4) - 3);
    }
}

static void Frenzy(LocalScene *scene, float t)
{
    for (int i = 0; i < 4; i++) {
        float age = t - i * 0.65f;
        LocalSceneActor *fish = Pokemon(scene, i % 2 ? SPECIES_MAGIKARP : SPECIES_FINNEON, 795 + i * 1.5f, 793 + i % 2, DIR_WEST, age);
        fish->effect = LOCAL_WAKE;
        fish->lift = 13 * Hop(age, 2.6f, 0.85f);
        fish->dip = 7 * (1 - Hop(age, 2.6f, 0.85f));
    }
    for (int i = 0; i < 2; i++) {
        float angle = t * 1.3f + i * CIRCLE / 2;
        LocalSceneActor *bird = Pokemon(scene, SPECIES_WINGULL, 797 + 3 * cosf(angle), 793.5f + 1.4f * sinf(angle), sinf(angle) > 0 ? DIR_WEST : DIR_EAST, t * 2);
        bird->lift = 22 - 10 * Hop(t - i * 2, 4, 1);
    }
}

static void Guardian(LocalScene *scene, float t, float approach)
{
    float close = fminf(1, fmaxf(0, approach));
    Pokemon(scene, SPECIES_LUXRAY, 295, 715 + close, DIR_SOUTH, t)->effect = approach >= 0 && approach < 1 ? LOCAL_SPARKS : LOCAL_NONE;
    for (int i = 0; i < 3; i++) {
        float x = 295 + (i - 1) * (2.5f - close);
        LocalSceneActor *cub = Pokemon(scene, SPECIES_SHINX, x, 714 - close * (i == 1 ? 2 : 1), close ? DIR_NORTH : DIR_SOUTH, t);
        cub->lift = 4 * Hop(t - i * 0.3f, 2, 0.45f) * (1 - close);
    }
}

static void Meteors(LocalScene *scene, float t, BOOL sprites)
{
    if (sprites) {
        Pokemon(scene, SPECIES_LUNATONE, 141, 852, DIR_NORTH, t)->lift = 4 + 2 * sinf(t * 2);
    }
    for (int i = 0; i < 4; i++) {
        float age = Cycle(t - i * 1.1f, 4.4f);
        if (age < 1.6f) {
            Prop(scene, LOCAL_METEOR, 146 - age * 6, 850 + i, 42 - age * 22);
        }
    }
}

static void Parade(LocalScene *scene, float t)
{
    static const int species[] = { SPECIES_HAPPINY, SPECIES_BUNEARY, SPECIES_MIME_JR };
    for (int i = 0; i < 6; i++) {
        LocalSceneActor *a;
        if (i % 2) {
            a = Pokemon(scene, species[i / 2], 477, 693, DIR_EAST, t);
            a->lift = 6 * Hop(t - i * 0.2f, 2, 0.5f);
        } else {
            a = AddActor(scene, i == 2 ? OBJ_EVENT_GFX_POKEMON_BREEDER_M : OBJ_EVENT_GFX_POKEMON_BREEDER_F, 477, 693, DIR_EAST);
            if (Cycle(t - i, 6) < 1) {
                a->effect = LOCAL_NOTE;
            }
        }
        Circuit(a, 5, 2, 2 * t - i * 14.0f / 6);
    }
}

// approach is negative until the player has come close on this visit.
void RareEvents_Plan(LocalScene *scene, int event, BOOL sprites, float t, float approach)
{
    *scene = (LocalScene) { .event = event, .name = gRareSightings[event].name };
    switch (event) {
    case RARE_MOON:
        MoonDance(scene, t);
        break;
    case RARE_MIGRATION:
        Migration(scene, t);
        break;
    case RARE_GIANT: {
        LocalSceneActor *giant = Pokemon(scene, SPECIES_STEELIX, 14, 25, DIR_SOUTH, 0);
        giant->dip = 4 + sinf(t * 2);
        giant->effect = LOCAL_SLEEP;
        break;
    }
    case RARE_REUNION:
        Reunion(scene, t, approach);
        break;
    case RARE_STRANDED:
        Stranded(scene, t, approach);
        break;
    case RARE_PROCESSION:
        Procession(scene, t);
        break;
    case RARE_CAMP:
        Prop(scene, LOCAL_CAMP, 229, 562, 0);
        for (int i = 0; i < 5; i++) {
            Prop(scene, LOCAL_PRINT, 230 + i, 562 - i * 0.4f, 0.5f);
        }
        if (approach >= 0) {
            Prop(scene, LOCAL_EYES, 235, 560, 9 + sinf(t * 2));
        }
        break;
    case RARE_FRENZY:
        Frenzy(scene, t);
        break;
    case RARE_GUARDIAN:
        Guardian(scene, t, approach);
        break;
    case RARE_SHADOW: {
        float flight = approach < 0 ? 0 : fminf(1, approach / 2);
        if (flight < 1) {
            LocalSceneActor *a = Pokemon(scene, SPECIES_CRESSELIA, 81 + 2 * flight, 847, DIR_EAST, t);
            a->effect = LOCAL_SILHOUETTE;
            a->fade = flight * flight;
            a->lift = 12 + sinf(t * 3) * 2 + 60 * flight * flight;
        }
        break;
    }
    case RARE_METEORS:
        Meteors(scene, t, sprites);
        break;
    case RARE_PARADE:
        Parade(scene, t);
        break;
    }
}
