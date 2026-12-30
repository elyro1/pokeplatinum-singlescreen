#include "port/visuals/rare_events.h"

#include "local_scene_motion.h"

_Static_assert(RARE_END - 1 <= 32, "Expand the discovery mask in RunConfig");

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
    [RARE_DOUBLE] = { "Ditto in disguise", "Sandgem Town, watch the two scientists by the lab", MAP_HEADER_SANDGEM_TOWN, 8, 15, 9, 7 },
    [RARE_JUGGLER] = { "The high throw", "Jubilife City, join the crowd southeast of Jubilife TV", MAP_HEADER_JUBILIFE_CITY, 12, 19, 7, 1 },
    [RARE_DIG] = { "A spiral in the dust", "Oreburgh City, inspect the dig north of the mine", MAP_HEADER_OREBURGH_CITY, 7, 16, 8, 5 },
    [RARE_LANTERNS] = { "Lantern drift", "Canalave City, walk along the canal by the ferry", MAP_HEADER_CANALAVE_CITY, 19, 23, 10, 4 },
    [RARE_FIREFLIES] = { "Firefly waltz", "Eterna Forest, look for lights near the south entrance", MAP_HEADER_ETERNA_FOREST, 20, 2, 6, 2 },
    [RARE_SNOWMAN] = { "The finishing touch", "Snowpoint City, watch the children in the snow", MAP_HEADER_SNOWPOINT_CITY, 9, 17, 7, 4 },
    [RARE_HATCH] = { "A new arrival", "Solaceon Town, watch for movement outside the Day Care", MAP_HEADER_SOLACEON_TOWN, 6, 12, 9, 2 },
    [RARE_FUSION] = { "Magnetic attraction", "Valley Windworks, approach the trio outside", MAP_HEADER_VALLEY_WINDWORKS_OUTSIDE, 15, 21, 8, 7 },
    [RARE_CHORUS] = { "Marsh choir", "Route 212 south, follow the notes by the pond", MAP_HEADER_ROUTE_212_SOUTH, 17, 22, 6, 0 },
    [RARE_DUEL] = { "Locking horns", "Route 208, watch the contest outside the Berry Master's house", MAP_HEADER_ROUTE_208, 10, 16, 7, 6 },
    [RARE_TREASURE] = { "Message in a bottle", "Route 219, find the bottle and follow the prints to the X", MAP_HEADER_ROUTE_219, 5, 18, 10, 9 },
    [RARE_FIREWORKS] = { "Harbour fireworks", "Sunyshore City, near the lighthouse on a clear night", MAP_HEADER_SUNYSHORE_CITY, 20, 23, 12, 3 },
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
    switch (event) {
    case RARE_CAMP:
    case RARE_METEORS:
    case RARE_JUGGLER:
    case RARE_DIG:
    case RARE_LANTERNS:
    case RARE_FIREFLIES:
    case RARE_SNOWMAN:
    case RARE_TREASURE:
    case RARE_FIREWORKS:
        return FALSE;
    default:
        return TRUE;
    }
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
        if ((id == RARE_MOON || id == RARE_METEORS || id == RARE_SHADOW || id == RARE_FIREWORKS)
            && now.weather != OVERWORLD_WEATHER_CLEAR && now.weather != OVERWORLD_WEATHER_CLEAR_8 && now.weather != OVERWORLD_WEATHER_CLEAR_13) {
            continue;
        }
        return id;
    }
    return RARE_NONE;
}

BOOL RareEvents_InReach(const LocalScene *seen, int x, int z, BOOL *trail)
{
    int event = seen->event;
    float radius = event == RARE_FRENZY || event == RARE_METEORS || event == RARE_LANTERNS ? 5 : 3;
    if (event == RARE_TREASURE) {
        radius = *trail ? 1.5f : 2;
    }
    for (int i = 0; i < seen->count; i++) {
        const LocalSceneActor *a = &seen->actors[i];
        if ((event == RARE_REUNION && !a->species)
            || (event == RARE_HATCH && a->effect != LOCAL_EGG)
            || (event == RARE_DIG && a->effect != LOCAL_DUST)
            || (event == RARE_TREASURE && a->effect != (*trail ? LOCAL_CROSS : LOCAL_BOTTLE))) {
            continue;
        }
        float dx = a->x - x, dz = a->z - z;
        if (dx * dx + dz * dz > radius * radius) {
            continue;
        }
        if (event == RARE_TREASURE && !*trail) {
            *trail = TRUE;
            return FALSE;
        }
        return TRUE;
    }
    return FALSE;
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

static void DoubleTake(LocalScene *scene, float t, float approach)
{
    LocalSceneActor *scientist = AddActor(scene, OBJ_EVENT_GFX_SCIENTIST_M, 169, 846, DIR_EAST);
    if (approach < 0) {
        LocalSceneActor *copy = AddActor(scene, OBJ_EVENT_GFX_SCIENTIST_M, 172, 846, DIR_WEST);
        scientist->dip = 5 * Hop(t, 3, 1);
        copy->dip = 5 * Hop(t - 0.35f, 3, 1);
        if (Cycle(t, 3) > 2) {
            scientist->dir = DIR_SOUTH;
        }
        if (Cycle(t - 0.35f, 3) > 2) {
            copy->dir = DIR_SOUTH;
        }
    } else {
        scientist->lift = 5 * Hop(approach, 2, 0.4f);
        LocalSceneActor *ditto = Pokemon(scene, SPECIES_DITTO, 172, 846, DIR_WEST, t);
        ditto->lift = 8 * Hop(approach, 1, 0.6f);
        ditto->effect = approach < 1 ? LOCAL_DUST : LOCAL_NOTE;
    }
}

static void Juggler(LocalScene *scene, float t, float approach)
{
    LocalSceneActor *clown = AddActor(scene, OBJ_EVENT_GFX_CLOWN, 172, 759, DIR_SOUTH);
    clown->frame = (int)(t * 5) % 4;
    for (int i = 0; i < 3; i++) {
        float age = Cycle(t - i, 3);
        float phase = Cycle(age, 1.5f);
        float arc = fminf(1, phase / 1.3f);
        float height = 40;
        if (approach >= 0 && !i) {
            height += 13 * fminf(1, approach);
        }
        // Alternate hands. The ball drops outside the next throw.
        float x = (age < 1.5f ? 1 : -1) * (2 * arc - 0.85f - 1.5f * fmaxf(0, phase - 1.3f));
        Prop(scene, LOCAL_BALL, 172 + x, 759.2f, 14 + height * 4 * arc * (1 - arc));
    }
    for (int i = 0; i < 2; i++) {
        LocalSceneActor *child = AddActor(scene, i ? OBJ_EVENT_GFX_SCHOOL_KID_M : OBJ_EVENT_GFX_SCHOOL_KID_F, 170 + 4 * i, 760, i ? DIR_WEST : DIR_EAST);
        child->lift = 4 * Hop(t - i * 0.2f, 1.8f, 0.45f);
    }
}

static void FossilDig(LocalScene *scene, float t, float approach)
{
    if (approach < 1) {
        Prop(scene, LOCAL_DUST, 301.5f, 781, 0);
    }
    if (approach >= 0) {
        Prop(scene, LOCAL_FOSSIL, 301.5f, 781, approach < 1 ? 6 * Hop(approach, 1, 1) : 0);
    }
    for (int i = 0; i < 2; i++) {
        LocalSceneActor *worker = AddActor(scene, OBJ_EVENT_GFX_WORKER, 300 + i * 3, 781, i ? DIR_WEST : DIR_EAST);
        if (approach < 0) {
            worker->dip = 6 * Hop(t - i * 0.6f, 1.2f, 0.8f);
        } else {
            worker->effect = LOCAL_NOTE;
            worker->lift = 4 * Hop(approach - i * 0.3f, 2, 0.6f);
        }
    }
}

static void Lanterns(LocalScene *scene, float t)
{
    for (int i = 0; i < 6; i++) {
        float age = Cycle(t - i * 2, 12);
        float x = 44.6f + (i % 2) * 1.4f + 0.3f * sinf(age);
        LocalSceneActor *a = Prop(scene, LOCAL_LANTERN, x, 739 + age * 0.5f, 1 + sinf(age * 3));
        a->fade = fmaxf(0, 1 - fminf(age, 12 - age));
    }
}

static void Fireflies(LocalScene *scene, float t, float approach, BOOL sprites)
{
    // Keep the clearing south of the lights free for the wandering Bug Catcher.
    float close = fminf(1, fmaxf(0, approach / 2));
    for (int i = 0; i < 6; i++) {
        float angle = CIRCLE * i / 6 + t + close * CIRCLE;
        float x = 25.5f + (1.9f - 0.3f * close) * cosf(angle);
        Prop(scene, LOCAL_BEACON, x, 78 + sinf(angle), 11 + 6 * sinf(angle * 2 + t) + 40 * close);
    }
    if (sprites && close > 0) {
        for (int i = 0; i < 2; i++) {
            LocalSceneActor *bug = Pokemon(scene, i ? SPECIES_ILLUMISE : SPECIES_VOLBEAT, 25.5f + (i ? 1 : -1) * close, 78, i ? DIR_WEST : DIR_EAST, t);
            bug->lift = 4 + 3 * sinf(t * 3 + i);
            bug->fade = 1 - close;
        }
    }
}

static void Snowman(LocalScene *scene, float t, float approach)
{
    float progress = fminf(1, fmaxf(0, approach / 1.5f));
    if (progress < 1) {
        for (int i = -1; i <= 1; i += 2) {
            float x = 366 + i * (1 - progress) * (1.6f + 0.3f * sinf(3 * t));
            Prop(scene, LOCAL_SNOWBALL, x, 225, 3 + (i + 1) * 5 * progress + 7 * sinf(progress * CIRCLE / 2));
        }
    } else {
        Prop(scene, LOCAL_SNOWMAN, 366, 225, 0);
    }
    for (int i = 0; i < 2; i++) {
        LocalSceneActor *child = AddActor(scene, i ? OBJ_EVENT_GFX_SCHOOL_KID_F : OBJ_EVENT_GFX_SCHOOL_KID_M, 363 + 6 * i, 225, i ? DIR_WEST : DIR_EAST);
        if (progress < 1) {
            child->dip = 5 * Hop(t, 2, 1);
        } else {
            child->lift = 5 * Hop(approach - i * 0.3f, 1.5f, 0.5f);
            child->effect = LOCAL_NOTE;
        }
    }
}

static void Hatching(LocalScene *scene, float t, float approach)
{
    if (approach < 1) {
        float shake = approach < 0 ? Hop(t, 2.5f, 0.75f) : 1;
        Prop(scene, LOCAL_EGG, 557 + 0.15f * shake * sinf(t * 25), 648, 2 * shake);
    } else {
        Pokemon(scene, SPECIES_TOGEPI, 557, 648, DIR_SOUTH, t)->lift = 7 * Hop(approach - 1, 1.4f, 0.6f);
    }
    if (approach >= 0 && approach < 2) {
        Prop(scene, LOCAL_STARS, 557, 648, 4);
    }
    LocalSceneActor *breeder = AddActor(scene, OBJ_EVENT_GFX_POKEMON_BREEDER_F, 559, 648, DIR_WEST);
    if (approach < 1) {
        breeder->dip = 4 * Hop(t, 2.5f, 1);
    } else {
        breeder->effect = LOCAL_NOTE;
    }
}

static void Fusion(LocalScene *scene, float t, float approach)
{
    if (approach < 2) {
        float close = fmaxf(0, approach / 2);
        for (int i = 0; i < 3; i++) {
            float angle = CIRCLE * (i / 3.0f + close * close) + t;
            float x = 2 * (1 - close) * cosf(angle), z = 1.5f * (1 - close) * sinf(angle);
            Pokemon(scene, SPECIES_MAGNEMITE, 237 + x, 658 + z, x < 0 ? DIR_EAST : DIR_WEST, t)->lift = 8 + z * 3;
        }
    } else {
        Pokemon(scene, SPECIES_MAGNETON, 237, 658, DIR_SOUTH, t)->lift = 8 + 3 * sinf(t * 3);
    }
    if (approach >= 0 && approach < 3) {
        Prop(scene, LOCAL_SPARKS, 237, 658, 7);
    }
}

static void Chorus(LocalScene *scene, float t, float approach)
{
    float beat = Cycle(t, 4);
    LocalSceneActor *leader = Pokemon(scene, SPECIES_POLITOED, 518, 848, DIR_SOUTH, t);
    leader->lift = 5 * Hop(beat, 4, 0.6f);
    if (beat < 1) {
        leader->effect = LOCAL_NOTE;
    }
    for (int i = 0; i < 4; i++) {
        float reply = beat - (approach < 0 ? 1 + 0.6f * i : 1);
        LocalSceneActor *singer = Pokemon(scene, SPECIES_POLIWAG, 516 + 1.5f * i, 850, DIR_NORTH, t);
        if (reply >= 0 && reply < 0.8f) {
            singer->effect = LOCAL_NOTE;
            singer->lift = 5 * Hop(reply, 4, 0.6f);
        }
    }
}

static void Duel(LocalScene *scene, float t, float approach)
{
    float clash = approach < 0 ? 0 : fminf(1, approach * 2);
    float push = clash * 0.65f * sinf(t * 3);
    for (int i = 0; i < 2; i++) {
        float x = 436.5f + push + (i ? 1 : -1) * (1.5f - 0.75f * clash);
        LocalSceneActor *bug = Pokemon(scene, i ? SPECIES_HERACROSS : SPECIES_PINSIR, x, 717, i ? DIR_WEST : DIR_EAST, t);
        bug->dip = 3 * Hop(t - i, 2, 0.7f);
    }
    if (clash == 1) {
        Prop(scene, LOCAL_DUST, 436.5f + push, 717, 0);
    }
}

static void Treasure(LocalScene *scene, float t, float approach, BOOL trail)
{
    if (!trail) {
        Prop(scene, LOCAL_BOTTLE, 175, 872, 1 + sinf(t * 3));
        Prop(scene, LOCAL_SPARKS, 175, 872, 0);
    } else if (approach < 0) {
        Prop(scene, LOCAL_CROSS, 169, 872, 0.5f);
        for (int i = 1; i <= 5; i++) {
            Prop(scene, LOCAL_PRINT, 169 + i, 872, 0.5f);
        }
    } else {
        Prop(scene, LOCAL_CHEST, 169, 872, 5 * sinf(fminf(1, approach) * CIRCLE / 2));
        Prop(scene, LOCAL_SPARKS, 169, 872, 3);
    }
}

float RareEvents_FireworkAge(float t, int index)
{
    return Cycle(t - index * 1.1f, 3.3f);
}

static void Fireworks(LocalScene *scene, float t)
{
    AddActor(scene, OBJ_EVENT_GFX_LASS, 879, 792, DIR_NORTH);
    AddActor(scene, OBJ_EVENT_GFX_SCHOOL_KID_M, 882, 792, DIR_NORTH);
    for (int i = 0; i < 3; i++) {
        float age = RareEvents_FireworkAge(t, i);
        if (age < 2.1f) {
            LocalSceneActor *burst = Prop(scene, LOCAL_FIREWORK, 878 + 2.5f * i, 791, 8 + fminf(1, age / 0.75f) * (i == 1 ? 37 : 28));
            burst->frame = i;
            burst->fade = fmaxf(0, (age - 1.6f) * 2);
        }
    }
}

// approach is negative until the player has come close on this visit.
void RareEvents_Plan(LocalScene *scene, int event, BOOL sprites, float t, float approach, BOOL trail)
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
    case RARE_DOUBLE:
        DoubleTake(scene, t, approach);
        break;
    case RARE_JUGGLER:
        Juggler(scene, t, approach);
        break;
    case RARE_DIG:
        FossilDig(scene, t, approach);
        break;
    case RARE_LANTERNS:
        Lanterns(scene, t);
        break;
    case RARE_FIREFLIES:
        Fireflies(scene, t, approach, sprites);
        break;
    case RARE_SNOWMAN:
        Snowman(scene, t, approach);
        break;
    case RARE_HATCH:
        Hatching(scene, t, approach);
        break;
    case RARE_FUSION:
        Fusion(scene, t, approach);
        break;
    case RARE_CHORUS:
        Chorus(scene, t, approach);
        break;
    case RARE_DUEL:
        Duel(scene, t, approach);
        break;
    case RARE_TREASURE:
        Treasure(scene, t, approach, trail);
        break;
    case RARE_FIREWORKS:
        Fireworks(scene, t);
        break;
    }
}
