#include "port/visuals/field_wildlife.h"

#include <stdlib.h>
#include <string.h>

#include "constants/field/map_tile_behaviors.h"
#include "constants/player_avatar.h"
#include "constants/species.h"

#include "overlay005/land_data.h"
#include "port/assets/follower_assets.h"
#include "port/gameplay/wild_activity.h"
#include "port/gameplay/wild_behavior.h"
#include "port/gameplay/wild_terrain.h"
#include "port/gameplay/world_seed.h"
#include "port/visuals/field_land_model.h"
#include "port/visuals/field_lights.h"
#include "port/visuals/field_shore.h"

#include "field_wildlife_internal.h"
#include "map_header.h"
#include "overworld_pokemon.h"
#include "rtc.h"

#define CELL_SIZE   12
#define CELL_SPAN   5
#define SCHOOL_SIZE 6

// A site stays put as the camera moves. Hide and scatter are fractions, 0 to 1.
typedef struct {
    u32 key;
    int species;
    unsigned loaded;
    float acrossX, acrossZ;
    int facing[SCHOOL_SIZE];
    Vec3 home;
    float hide, scatter, alarm, sign;
    Vec3 fish[SCHOOL_SIZE];
    WildlifeGroup group;
} Site;

typedef struct {
    u16 graphics;
    float colors[SPRITE_COLORS][3];
    SpriteFrame frames[6];
    int top[6], bottom[6], side;
} Art;

typedef struct {
    Vec3 center;
    float radius;
    u32 key;
} Roof;

typedef struct {
    int species, sign;
    float start, length;
    Vec3 from;
} Crossing;

static struct {
    FieldSystem *field;
    int map, region, debug, partner;
    BOOL cave, coast, night;
    u32 seed;
    SpriteView view;
    Vec3 player, motion;
    float time, delta, still, speed, comfort, nextPass;
    Site sites[CELL_SPAN][CELL_SPAN];
    Crossing pass;
    Roof roofs[12];
    int roofCount, count;
    WildlifeSighting seen[64];
    WildlifeMember group[24];
    int groupCount;
} sWildlife;

float FieldWildlife_Comfort(void)
{
    return sWildlife.comfort;
}

enum Temperament {
    TIMID,
    CAUTIOUS,
    CURIOUS,
    PLAYFUL,
    AFFECTIONATE
};

static enum Temperament TemperamentOf(int species)
{
    switch (species) {
    case SPECIES_KECLEON:
    case SPECIES_ZUBAT:
    case SPECIES_MAGIKARP:
    case SPECIES_SNORUNT:
        return TIMID;
    case SPECIES_SWABLU:
    case SPECIES_SPHEAL:
    case SPECIES_FINNEON:
    case SPECIES_WOOPER:
    case SPECIES_STARLY:
    case SPECIES_SNEASEL:
        return CURIOUS;
    case SPECIES_DITTO:
    case SPECIES_BUIZEL:
    case SPECIES_MISDREAVUS:
    case SPECIES_MIME_JR:
    case SPECIES_HAUNTER:
    case SPECIES_YANMA:
    case SPECIES_VOLBEAT:
        return PLAYFUL;
    case SPECIES_BEAUTIFLY:
        return AFFECTIONATE;
    default:
        return CAUTIOUS;
    }
}

// Kin take precedence over the partner's usual temperament.
static int Affinity(int species)
{
    int partner = sWildlife.partner;
    if (!partner) {
        return 0;
    }
    WildBehavior companion = WildBehavior_Get(partner);
    if (companion.line == WildBehavior_Get(species).line) {
        return 1;
    }
    if (companion.temper == WILD_TEMPER_AGGRESSIVE || WildActivity_Hunts(partner, species)) {
        return -1;
    }
    if (companion.line == SPECIES_PIPLUP && (species == SPECIES_WOOPER || species == SPECIES_MAGIKARP || species == SPECIES_FINNEON)) {
        return 1;
    }
    return companion.temper == WILD_TEMPER_TIMID && companion.stage == 0 ? 1 : 0;
}

float FieldWildlife_Trust(int species)
{
    if (!sWildlife.field) {
        return 0;
    }
    static const float shy[] = { 1, 0, -0.5f, -1.5f, -0.5f };
    int affinity = Affinity(species);
    float t = sWildlife.still - shy[TemperamentOf(species)] + 2 * affinity;
    return Smooth(4, 10, t) * (affinity < 0 ? 0.45f : 1);
}

float Wildlife_AlarmRange(int species)
{
    static const float margin[] = { 6, 0, -3, -9, -5 };
    float range = sWildlife.speed > 80 ? 80 : 46;
    if (PlayerAvatar_GetPlayerState(sWildlife.field->playerAvatar) == PLAYER_AVATAR_CYCLING) {
        range = 104;
    }
    return range + margin[TemperamentOf(species)] - 14 * Affinity(species);
}

// Read last frame's signals before updating anyone, so array order cannot spread trust instantly.
void Wildlife_Confidence(WildlifeGroup *group, int species, u32 key, int count, float distance, BOOL startled)
{
    if (!sWildlife.field || count > WILDLIFE_GROUP_SIZE) {
        return;
    }
    if (!group->initialized) {
        int first = (int)(Random(key, species) * WILDLIFE_PERSONALITIES);
        int stride = 1 + (int)(Random(key, species + 1) * (WILDLIFE_PERSONALITIES - 1));
        for (int i = 0; i < count; i++) {
            group->member[i].personality = (first + stride * i) % WILDLIFE_PERSONALITIES;
        }
        group->initialized = TRUE;
    }
    int settled = 0;
    for (int i = 0; i < count; i++) {
        settled += group->member[i].confidence >= 0.68f;
    }
    int affinity = Affinity(species);
    float dt = sWildlife.delta;
    BOOL safe = !startled && sWildlife.still > 0.35f && distance < 144;
    for (int i = 0; i < count; i++) {
        WildlifeMood *m = &group->member[i];
        int others = settled - (m->confidence >= 0.68f);
        float signal = safe ? fminf(1, others * 0.55f) : 0;
        m->encouragement += (signal - m->encouragement) * fminf(1, dt * 3);
        float rate = 0.065f + 0.04f * m->personality + 0.24f * m->encouragement;
        float limit = affinity < 0 ? 0.45f : 1;
        if (safe) {
            m->confidence = fminf(limit, m->confidence + dt * rate * (1 + affinity * 0.35f));
        } else {
            float loss = startled ? 2.8f - 0.38f * m->personality : 0.6f;
            m->confidence = fmaxf(0, m->confidence - dt * loss);
        }
        if (sWildlife.groupCount < NELEMS(sWildlife.group)) {
            sWildlife.group[sWildlife.groupCount++] = (WildlifeMember) { species, i, m->personality, m->confidence, m->encouragement };
        }
    }
}

int FieldWildlife_GetGroup(const FieldSystem *field, const WildlifeMember **members)
{
    *members = sWildlife.group;
    return field == sWildlife.field && field->location->mapHeaderID == sWildlife.map ? sWildlife.groupCount : 0;
}

int FieldWildlife_GetSightings(const FieldSystem *field, const WildlifeSighting **seen)
{
    *seen = sWildlife.seen;
    return field == sWildlife.field && field->location->mapHeaderID == sWildlife.map ? sWildlife.count : 0;
}

static void Record(int species, Vec3 p, const char *action)
{
    if (sWildlife.count < NELEMS(sWildlife.seen)) {
        sWildlife.seen[sWildlife.count++] = (WildlifeSighting) { species, p.x / 16, p.z / 16, p.y, action };
    }
}

static float Distance(Vec3 p)
{
    return hypotf(p.x - sWildlife.player.x, p.z - sWildlife.player.z);
}

static u32 PlaceKey(int x, int z)
{
    return (sWildlife.seed ^ (u32)x * 0x2f0b4c47u ^ (u32)z * 0x6c8e9cf5u) | 1u;
}

void FieldWildlife_Begin(FieldSystem *field, BOOL details, BOOL cave, enum FieldAtmosphereRegion region, float time)
{
    const SIM_Config_prj_type *config = SIM_Config_prj_GetConfig();
    sWildlife.count = sWildlife.roofCount = sWildlife.groupCount = 0;
    if (!details || !field->playerAvatar || !field->mapObjMan || !config->ambientWildlife || !config->livingWorld || !config->overworldEncounters || !FollowerAssets_Ready()) {
        sWildlife.field = NULL;
        sWildlife.comfort = 0;
        return;
    }
    const VecFx32 *pos = PlayerAvatar_GetPos(field->playerAvatar);
    Vec3 player = { pos->x / (float)FX32_ONE, pos->y / (float)FX32_ONE, pos->z / (float)FX32_ONE };
    int map = field->location->mapHeaderID;
    float step = Distance(player), dt = time - sWildlife.time;
    int hour = FieldVisuals_GetTime(GetSecondsSinceMidnight()) / 3600;
    if (field != sWildlife.field || map != sWildlife.map || dt < 0 || step > 160) {
        memset(&sWildlife, 0, sizeof(sWildlife));
        WildlifeRoutines_Reset();
        WildlifeEncounters_Reset();
        const char *debug = getenv("PLATINUM_DEBUG_WILDLIFE");
        sWildlife.debug = debug ? atoi(debug) : 0;
        sWildlife.field = field;
        sWildlife.map = map;
        sWildlife.coast = FieldShore_IsCoast(map);
        u32 seed = sWildlife.debug ? 1 : WorldSeed_Current(field->saveData);
        sWildlife.seed = seed ^ (u32)map * 0x27d4eb2fu ^ (u32)(hour / 2) * 0x165667b1u;
        sWildlife.nextPass = time + (sWildlife.debug ? 0.1f : 2 + 12 * Random(sWildlife.seed, 0));
        dt = 0;
    }
    dt = fminf(dt, 0.1f);
    if (dt > 0) {
        sWildlife.speed += (step / dt - sWildlife.speed) * fminf(8 * dt, 1);
    }
    if (step > 0.01f) {
        sWildlife.motion.x = (player.x - sWildlife.player.x) / step;
        sWildlife.motion.z = (player.z - sWildlife.player.z) / step;
    }
    sWildlife.partner = config->followerWorld ? FollowingPokemon_VisibleSpecies(field) : SPECIES_NONE;
    sWildlife.player = player;
    sWildlife.cave = cave;
    sWildlife.region = region;
    sWildlife.night = hour >= 19 || hour < 6;
    sWildlife.time = time;
    sWildlife.delta = dt;
    sWildlife.still = step > 0.01f ? 0 : sWildlife.still + dt;
    sWildlife.comfort = Smooth(4, 10, sWildlife.still);
}

BOOL Wildlife_Visible(Vec3 p)
{
    return InReach(&sWildlife.view, p) && PointVisible(sWildlife.field, p);
}

static const Art *VariantArt(OverworldPokemonAppearance appearance)
{
    u16 graphics = OverworldPokemonAssets_Resolve(&appearance);
    static Art cache[12];
    static int next;
    for (int i = 0; i < NELEMS(cache); i++) {
        if (cache[i].graphics == graphics) {
            return &cache[i];
        }
    }
    int side;
    const u8 *frames = PokemonVariantFrames(graphics, &side);
    if (!frames) {
        return NULL;
    }
    Art *art = &cache[next];
    next = (next + 1) % NELEMS(cache);
    art->graphics = graphics;
    art->side = side;
    int bytes = side * side / 2;
    LoadColors(frames + TEXTURE_FRAMES * bytes + (appearance.shiny ? SPRITE_COLORS * 2 : 0), art->colors);
    for (int i = 0; i < NELEMS(art->frames); i++) {
        SpriteFrame *frame = &art->frames[i];
        LoadFrame(frames + i * bytes, side, frame);
        art->top[i] = frame->count ? frame->runs[0].y : 0;
        art->bottom[i] = frame->count ? frame->runs[frame->count - 1].y + 1 : side;
    }
    return art;
}

static const Art *GetArt(int species)
{
    return VariantArt((OverworldPokemonAppearance) { .species = species });
}

// Feet at p. As the animal dives into cover, clip off the submerged rows.
static void DrawPortrait(WildlifePortrait look, Vec3 p, float bury, BOOL inverted, const char *action)
{
    int pose = look.pose;
    float size = look.size, tilt = look.tilt;
    if (bury >= 1 || look.opacity < 0.03f || !Wildlife_Visible(p)) {
        return;
    }
    const Art *art = VariantArt(look.appearance);
    if (!art) {
        return;
    }
    const SpriteFrame *frame = &art->frames[pose];
    SpriteView view = sWildlife.view;
    if (size != 1 || tilt != 0) {
        Vec3 u = view.up, r = view.right;
        float c = size * cosf(tilt), s = size * sinf(tilt);
        view.right = (Vec3) { c * r.x + s * u.x, c * r.y + s * u.y, c * r.z + s * u.z };
        view.up = (Vec3) { c * u.x - s * r.x, c * u.y - s * r.y, c * u.z - s * r.z };
    }
    if (look.centered) {
        float center = 0.5f * (art->bottom[pose] - art->top[pose]);
        p = Offset(p, -center * view.up.x, -center * view.up.y, -center * view.up.z);
    }
    if (look.appearance.species == SPECIES_MISDREAVUS || look.appearance.species == SPECIES_UNOWN) {
        view.light = (Vec3) { 0.88f, 0.86f, 1 };
    }
    int dip = (int)(bury * (art->bottom[pose] - art->top[pose]));
    if (look.opacity < 1) {
        SIM_SetFieldEffect(0, 0);
        G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, 46, (int)(look.opacity * 30 + 1), GX_POLYGON_ATTR_MISC_FOG);
        G3_Begin(GX_BEGIN_QUADS);
    } else {
        BeginSprite();
    }
    for (int i = 0; i < frame->count; i++) {
        const Run *run = &frame->runs[i];
        int y = (inverted ? run->y - art->top[pose] : art->bottom[pose] - run->y - 1) - dip;
        if (y >= 0) {
            int x = look.right ? art->side / 2 - run->x - run->length : run->x - art->side / 2;
            G3_Color(Lit(&view, art->colors[run->color]));
            // Roosting Zubat fold their wings against their sides.
            float scale = inverted ? 0.55f : 1;
            if (look.reflection) {
                float ripple = sinf(0.86f * y + sWildlife.time * 4);
                Vec3 water = Offset(p, ripple * 0.9f, 0, (y + 0.5f) * size);
                WorldQuad(&view.origin, Offset(water, (x + run->length / 2.0f) * size, 0, 0), (Vec3) { run->length * size / 2, 0, 0 }, (Vec3) { 0, 0, size / 2 });
            } else {
                FacingRun(&view, p, x * scale, y, run->length * scale, 0);
            }
        }
    }
    G3_End();
    Record(look.appearance.species, p, action);
}

void Wildlife_Portrait(WildlifePortrait look, Vec3 p, const char *action)
{
    DrawPortrait(look, p, 0, FALSE, action);
}

static void DrawAnimal(int species, Vec3 p, int pose, BOOL right, float bury, BOOL inverted, float size, float tilt, const char *action)
{
    WildlifePortrait look = { .appearance.species = species, .pose = pose, .right = right, .size = size, .tilt = tilt, .opacity = 1 };
    DrawPortrait(look, p, bury, inverted, action);
}

static void Animal(int species, Vec3 p, int pose, BOOL right, float bury, BOOL inverted, const char *action)
{
    DrawAnimal(species, p, pose, right, bury, inverted, 1, 0, action);
}

void Wildlife_Sprite(int species, Vec3 p, int pose, BOOL right, float bury, float scale, float tilt, const char *action)
{
    DrawAnimal(species, p, pose, right, bury, FALSE, scale, tilt, action);
}

void Wildlife_Puff(Vec3 p, float radius, float opacity, GXRgb color)
{
    if (!Wildlife_Visible(p) || opacity < 0.02f) {
        return;
    }
    const SpriteView *v = &sWildlife.view;
    BeginLayer(opacity, color);
    WorldQuad(&v->origin, p, (Vec3) { radius, 0, 0 }, (Vec3) { 0, radius * v->up.y, radius * v->up.z });
    G3_End();
}

static BOOL Water(u8 tile)
{
    return tile == TILE_BEHAVIOR_WATER_RIVER || tile == TILE_BEHAVIOR_WATER_SEA;
}

static BOOL Snow(u8 tile)
{
    return TileBehavior_IsSnow(tile) || TileBehavior_IsSnowWithShadows(tile);
}

static BOOL Open(FieldSystem *field, int x, int z)
{
    return TileBehavior(field, x, z) != 255 && !TerrainCollisionManager_CheckCollision(field, x, z);
}

// Choose actual habitat before rolling a species. The two neighbours leave room
// for a scuttle or a tunnel, and the water border keeps a school clear of land.
static int Habitat(FieldSystem *field, int x, int z, u32 key)
{
    u8 tile = TileBehavior(field, x, z);
    if (tile == 255 || TerrainCollisionManager_CheckCollision(field, x, z)) {
        return SPECIES_NONE;
    }
    if (Water(tile)) {
        for (int i = 0; i < 9; i++) {
            if (!Water(TileBehavior(field, x + i % 3 - 1, z + i / 3 - 1))) {
                return SPECIES_NONE;
            }
        }
        return SPECIES_FINNEON;
    }
    if (sWildlife.cave) {
        return (tile == TILE_BEHAVIOR_CAVE_FLOOR || tile == TILE_BEHAVIOR_MOUNTAIN_FLOOR || tile == TILE_BEHAVIOR_NONE)
                && Open(field, x - 1, z) && Open(field, x + 1, z)
            ? SPECIES_ZUBAT
            : SPECIES_NONE;
    }
    if (sWildlife.region == FIELD_ATMOSPHERE_FOREST && z > LandDataManager_GetOffsetTileZ(field->landDataMan)
        && x >= LandDataManager_GetOffsetTileX(field->landDataMan) && TileBehavior(field, x, z - 1) != 255
        && TerrainCollisionManager_CheckCollision(field, x, z - 1) && WildTerrain_Cover(field, x, z - 1) == WILD_COVER_TREE) {
        if (sWildlife.debug == SPECIES_BURMY || sWildlife.debug == SPECIES_SPINARAK) {
            return sWildlife.debug;
        }
        return Random(key, 2) < 0.5f ? SPECIES_BURMY : SPECIES_SPINARAK;
    }
    if ((sWildlife.coast && TileBehavior_IsSand(tile)) || Snow(tile)) {
        if (Snow(tile) && (sWildlife.debug == SPECIES_SNORUNT || (!sWildlife.debug && Random(key, 2) < 0.5f))) {
            return SPECIES_SNORUNT;
        }
        for (int i = -1; i <= 1; i += 2) {
            u8 next = TileBehavior(field, x + i, z);
            if (!(Snow(tile) ? Snow(next) : TileBehavior_IsSand(next)) || !Open(field, x + i, z)) {
                return SPECIES_NONE;
            }
        }
        return Snow(tile) ? SPECIES_SWINUB : SPECIES_KRABBY;
    }
    return SPECIES_NONE;
}

// A small pond can span several cells. Leave space between neighbouring groups.
static BOOL Crowded(int species, Vec3 point)
{
    float space = species == SPECIES_FINNEON || species == SPECIES_ZUBAT ? 112 : 56;
    for (int i = 0; i < CELL_SPAN; i++) {
        for (int j = 0; j < CELL_SPAN; j++) {
            const Site *other = &sWildlife.sites[i][j];
            if (other->species == species && hypotf(point.x - other->home.x, point.z - other->home.z) < space) {
                return TRUE;
            }
        }
    }
    return FALSE;
}

static void Settle(Site *site, int x, int z, u32 key)
{
    *site = (Site) { .key = key, .alarm = -1 };
    if (!sWildlife.debug && Random(key, 0) > (sWildlife.cave ? 0.38f : 0.72f)) {
        return;
    }
    FieldSystem *field = sWildlife.field;
    int start = (int)(Random(key, 1) * CELL_SIZE * CELL_SIZE);
    for (int i = 0; i < CELL_SIZE * CELL_SIZE; i++) {
        // 53 is coprime to the number of tiles in a cell.
        int index = (start + i * 53) % (CELL_SIZE * CELL_SIZE);
        int tx = x + index % CELL_SIZE, tz = z + index / CELL_SIZE;
        int species = Habitat(field, tx, tz, key);
        if (!species || (sWildlife.debug && sWildlife.debug != species)) {
            continue;
        }
        Vec3 p = { tx * 16 + 8, 0, tz * 16 + 8 };
        if (Crowded(species, p) || !GroundHeight(field, p.x, p.z, sWildlife.player.y, &p.y)) {
            continue;
        }
        if (species != SPECIES_FINNEON && (Distance(p) < 40 || ObjectNear(field, p.x, p.z, 24))) {
            continue;
        }
        if (species == SPECIES_FINNEON && sWildlife.coast) {
            p.y = fmaxf(p.y, FIELD_SEA_LEVEL);
        }
        site->home = p;
        site->species = species;
        for (int j = 0; j < SCHOOL_SIZE; j++) {
            site->fish[j] = p;
            site->fish[j].x += 10 * cosf(j * TAU / SCHOOL_SIZE);
            site->fish[j].z += 10 * sinf(j * TAU / SCHOOL_SIZE);
        }
        return;
    }
}

static void Bats(Site *site, BOOL alarm)
{
    if (alarm && site->alarm < 0) {
        site->alarm = sWildlife.time;
        site->sign = site->home.x > sWildlife.player.x ? 1 : -1;
    }
    for (int i = 0; i < 4; i++) {
        float age = site->alarm < 0 ? -1 : sWildlife.time - site->alarm - i * 0.085f;
        Vec3 p = site->home;
        p.x += (i - 1.5f) * 14 + 4 * sinf(i + site->key % 7);
        p.z += (i % 2) * 11;
        if (age < 0 && Wildlife_Visible(p)) {
            DrawFootShadow(&sWildlife.view, p, 39, 38 + i);
        }
        p.y += 39 + 5 * Random(site->key, i + 4);
        if (age < 0) {
            p.y += sinf(sWildlife.time * 2 + i);
            Animal(SPECIES_ZUBAT, p, FRONT, FALSE, 0, TRUE, "roost");
        } else if (age < 3.5f) {
            // Drop from the ceiling first, then spread out and climb.
            p.x += site->sign * (95 + 12 * i) * age * Smooth(0, 0.45f, age);
            p.z += (i - 1.5f) * 37 * age;
            p.y += 27 * age - 26 * Smooth(0, 0.28f, age) + 4 * sinf(15 * age);
            Animal(SPECIES_ZUBAT, p, SIDE + ((int)(age * 18) & 1), site->sign > 0, 0, FALSE, "fly");
        }
    }
}

static void Hanging(const Site *site, float t)
{
    Vec3 p = site->home;
    float length = site->species == SPECIES_BURMY ? 20 + 2 * sinf(t) : 25 + 9 * sinf(t * 0.8f);
    length = (length + 5 * FieldWildlife_Trust(site->species)) * (1 - site->hide);
    if (length < 1) {
        return;
    }
    p.y += 51 - length;
    p.x += length * 0.12f * sinf(t * 1.7f);
    p.z -= 5;
    if (!Wildlife_Visible(p)) {
        return;
    }
    Vec3 thread = { (site->home.x - p.x) / 2, (length - 10) / 2, -2 };
    if (thread.y > 0) {
        BeginSprite();
        G3_Color(site->species == SPECIES_SPINARAK ? GX_RGB(24, 25, 26) : GX_RGB(9, 8, 4));
        WorldQuad(&sWildlife.view.origin, (Vec3) { p.x + thread.x, p.y + 10 + thread.y, p.z + thread.z }, thread, (Vec3) { 0.3f, 0, 0 });
        G3_End();
    }
    Animal(site->species, p, FRONT + ((int)(t * 2) & 1), FALSE, site->hide, FALSE, site->hide > 0 ? "retract" : "hang");
}

// A low lip in front of the burrow. The darker lower edge keeps the
// disturbed snow visible against the snowfield even at noon.
static void Bank(Vec3 p, BOOL sand)
{
    static const float snow[][3] = { { 17, 21, 28 }, { 24, 28, 31 }, { 31, 31, 31 } };
    static const float beach[][3] = { { 21, 16, 10 }, { 29, 24, 16 }, { 31, 29, 23 } };
    const float (*colors)[3] = sand ? beach : snow;
    const SpriteView *v = &sWildlife.view;
    BeginSprite();
    G3_Color(Lit(v, colors[0]));
    FacingRun(v, p, -6, 0, 13, 1);
    FacingRun(v, p, 6, 1, 3, 1);
    G3_Color(Lit(v, colors[1]));
    FacingRun(v, p, -8, 1, 14, 1);
    FacingRun(v, p, -6, 2, 13, 1);
    FacingRun(v, p, -4, 3, 4, 1);
    G3_Color(Lit(v, colors[2]));
    FacingRun(v, p, -4, 4, 4, 1);
    FacingRun(v, p, 0, 3, 5, 1);
    FacingRun(v, p, -7, 3, 3, 1);
    G3_End();
}

static void Burrow(const Site *site, float t)
{
    Vec3 p = site->home;
    float hide = site->hide;
    BOOL crab = site->species == SPECIES_KRABBY;
    BOOL tunnelling = site->species == SPECIES_SWINUB;
    int pose = FRONT;
    const char *action;
    if (crab) {
        p.x += 15 * site->sign * Smooth(0, 0.6f, hide) + 4 * sinf(t * 2) * (1 - hide);
        pose += (int)(t * (hide > 0 ? 14 : 4)) & 1;
        hide = Smooth(0.52f, 1, hide);
        action = site->hide > 0 ? "scuttle" : "amble";
        if (Wildlife_Visible(p) && hide < 0.5f) {
            DrawFootShadow(&sWildlife.view, p, 0, 40);
        }
    } else if (tunnelling) {
        p.x += 16 * sinf(t);
        pose = SIDE + ((int)(t * 5) & 1);
        hide = fmaxf(hide, 0.88f - (0.56f + 0.26f * FieldWildlife_Trust(site->species)) * Smooth(-0.2f, 0.95f, sinf(t * 1.5f)));
        action = "tunnel";
    } else {
        hide = fmaxf(hide, 0.31f - 0.27f * FieldWildlife_Trust(site->species) + 0.07f * sinf(2 * t));
        action = "peek";
    }
    if (!Wildlife_Visible(p)) {
        return;
    }
    GXRgb powder = GX_RGB(26, 29, 31);
    if (!crab || hide > 0) {
        Bank(p, crab);
        for (int i = 3; tunnelling && i > 0; i--) {
            Vec3 q = p;
            q.x = site->home.x + 16 * sinf(t - i * 0.32f);
            q.z -= 3;
            Wildlife_Puff(q, 9 - i, 0.52f, GX_RGB(11, 16, 23));
            q.y += 2;
            Wildlife_Puff(q, 8 - i, 0.92f, powder);
        }
        for (int i = 0; i < 4 && (tunnelling || site->hide > 0); i++) {
            float u = fmodf(t * (crab ? 0.75f : 2) + 0.25f * i, 1);
            Vec3 q = { p.x + (i % 2 ? 1 : -1) * (2 + 5 * u), p.y + 2 + (crab ? 7 * u : 16 * u * (1 - u)), p.z + 2 };
            Wildlife_Puff(q, 2, 1 - u, crab ? GX_RGB(31, 31, 31) : powder);
        }
    }
    if (!crab) {
        // The lip already obscures the lowest rows. Leave the eyes above it.
        Vec3 up = sWildlife.view.up;
        p.x += 3 * up.x;
        p.y += 3 * up.y;
        p.z += 3 * up.z;
    }
    Animal(site->species, p, pose, cosf(t) > 0, hide, FALSE, action);
}

// Lay the silhouette on the water just above the surface mesh. A side view
// gives the whale its long body, the view from behind gives Mantine its wings.
static void Silhouette(int species, Vec3 p, int pose, float sign, float size, float opacity, const char *action)
{
    if (!Wildlife_Visible(p) || opacity < 0.02f) {
        return;
    }
    const Art *art = GetArt(species);
    if (!art) {
        return;
    }
    const SpriteFrame *frame = &art->frames[pose];
    float scale = size / art->side;
    SIM_SetFieldEffect(23, opacity);
    G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, 39, 31, GX_POLYGON_ATTR_MISC_FOG);
    G3_Color(GX_RGB(1, 5, 9));
    G3_Begin(GX_BEGIN_QUADS);
    for (int i = 0; i < frame->count; i++) {
        const Run *r = &frame->runs[i];
        // A silhouette needs only one quad per contiguous span of a row.
        int length = r->length;
        while (i + 1 < frame->count && frame->runs[i + 1].y == r->y && frame->runs[i + 1].x == r->x + length) {
            length += frame->runs[++i].length;
        }
        float x = (r->x + 0.5f * length - art->side / 2) * scale;
        float z = (r->y + 0.5f - 0.5f * (art->top[pose] + art->bottom[pose])) * scale;
        BOOL back = pose < FRONT;
        Vec3 center = { p.x - sign * (back ? z : x), p.y + 0.55f, p.z + (back ? x : z) };
        float a = scale * length / 2, b = scale / 2;
        WorldQuad(&sWildlife.view.origin, center, (Vec3) { back ? b : a, 0, 0 }, (Vec3) { 0, 0, back ? a : b });
    }
    G3_End();
    Record(species, p, action);
}

static BOOL InWater(Vec3 p)
{
    // Keep even the edge of a small silhouette off the bank.
    for (int i = 0; i < 4; i++) {
        int x = (int)floorf((p.x + (i & 1 ? 6 : -6)) / 16);
        int z = (int)floorf((p.z + (i & 2 ? 6 : -6)) / 16);
        if (!Water(TileBehavior(sWildlife.field, x, z))) {
            return FALSE;
        }
    }
    return TRUE;
}

static void School(Site *site, BOOL alarm)
{
    float dt = sWildlife.delta;
    for (int i = 0; !alarm && i < SCHOOL_SIZE && sWildlife.speed > 8; i++) {
        alarm = Distance(site->fish[i]) < 40;
    }
    if (alarm && PlayerAvatar_GetPlayerState(sWildlife.field->playerAvatar) == PLAYER_AVATAR_SURFING) {
        if (site->scatter == 0) {
            site->acrossX = -sWildlife.motion.z;
            site->acrossZ = sWildlife.motion.x;
        }
        site->alarm = sWildlife.time;
    }
    float age = sWildlife.time - site->alarm;
    BOOL startled = site->alarm >= 0 && age < 0.85f;
    site->scatter = startled ? fminf(1, site->scatter + 4 * dt) : fmaxf(0, site->scatter - dt * 0.52f);
    float t = sWildlife.time + 9 * Random(site->key, 3);
    float dx = sWildlife.player.x - site->home.x, dz = sWildlife.player.z - site->home.z;
    float distance = hypotf(dx, dz);
    Wildlife_Confidence(&site->group, SPECIES_FINNEON, site->key, SCHOOL_SIZE, distance, startled);
    float pull = FieldWildlife_Trust(SPECIES_FINNEON) * Smooth(144, 80, distance) * fminf(0.70f, fmaxf(0, 1 - 32 / fmaxf(distance, 1)));
    for (int i = 0; i < SCHOOL_SIZE; i++) {
        Vec3 *p = &site->fish[i];
        float phase = t * 0.95f + i * 0.19f;
        float side = i % 2 ? 1 : -1;
        float approach = pull * (0.50f + site->group.member[i].confidence * 0.50f);
        float x = site->home.x + approach * dx + 9 * sinf(phase) + (i / 2 - 1) * 9;
        float z = site->home.z + approach * dz + 6 * cosf(phase) + side * (6 + i % 3);
        // Fan out to either side of the passing surfer, then find the group again.
        float spread = site->scatter * (26 + i * 2);
        x += side * spread * site->acrossX;
        z += side * spread * site->acrossZ;
        float step = fminf(1, dt * (startled ? 6 : 2));
        Vec3 next = { p->x + (x - p->x) * step, p->y, p->z + (z - p->z) * step };
        // Slide along the shore instead of piling up at a corner.
        if (!InWater(next)) {
            next.x = p->x;
            if (!InWater(next)) {
                next.x = p->x + (x - p->x) * step;
                next.z = p->z;
                if (!InWater(next)) {
                    next = *p;
                }
            }
        }
        if (fabsf(x - p->x) > 0.5f) {
            site->facing[i] = x > p->x ? 1 : -1;
        }
        *p = next;
        Silhouette(SPECIES_FINNEON, *p, SIDE + ((int)(phase * 5) & 1), site->facing[i] ? site->facing[i] : 1, 12, 0.48f, site->scatter > 0 ? "scatter" : pull > 0 ? "approach"
                                                                                                                                                                  : "school");
    }
}

static void UpdateSite(Site *site)
{
    float distance = Distance(site->home);
    BOOL alarm = sWildlife.speed > 8 && distance < Wildlife_AlarmRange(site->species);
    if (site->species == SPECIES_ZUBAT) {
        Bats(site, alarm);
        return;
    }
    if (site->species == SPECIES_FINNEON) {
        School(site, alarm);
        return;
    }
    if (alarm || distance < 20 || (distance < 176 && ObjectNear(sWildlife.field, site->home.x, site->home.z, 18))) {
        if (site->hide == 0) {
            site->sign = site->home.x > sWildlife.player.x ? 1 : -1;
        }
        site->alarm = sWildlife.time;
    }
    BOOL afraid = site->alarm >= 0 && (sWildlife.time - site->alarm < 1.5f || distance < 64 - 44 * FieldWildlife_Trust(site->species));
    site->hide = afraid ? fminf(1, site->hide + sWildlife.delta * (site->species == SPECIES_KRABBY ? 1.3f : 3.5f))
                        : fmaxf(0, site->hide - sWildlife.delta * 0.65f);
    float t = sWildlife.time + Random(site->key, 3) * 9;
    if (site->species == SPECIES_BURMY || site->species == SPECIES_SPINARAK) {
        Hanging(site, t);
    } else {
        Burrow(site, t);
    }
}

static void DrawSites(void)
{
    int cx = (int)(sWildlife.player.x / (16 * CELL_SIZE));
    int cz = (int)(sWildlife.player.z / (16 * CELL_SIZE));
    for (int z = cz - CELL_SPAN / 2; z <= cz + CELL_SPAN / 2; z++) {
        for (int x = cx - CELL_SPAN / 2; x <= cx + CELL_SPAN / 2; x++) {
            if (x < 0 || z < 0) {
                continue;
            }
            int tx = x * CELL_SIZE, tz = z * CELL_SIZE;
            u32 key = PlaceKey(x, z);
            // Retry partially loaded cells only when another corner comes into range.
            unsigned loaded = 0;
            for (int i = 0; i < 4; i++) {
                if (TileBehavior(sWildlife.field, tx + (i & 1) * (CELL_SIZE - 1), tz + (i >> 1) * (CELL_SIZE - 1)) != 255) {
                    loaded |= 1u << i;
                }
            }
            if (!loaded) {
                continue;
            }
            Site *site = &sWildlife.sites[z % CELL_SPAN][x % CELL_SPAN];
            if (site->key != key || (!site->species && site->loaded != loaded)) {
                Settle(site, tx, tz, key);
                site->loaded = loaded;
            }
            if (site->species && Distance(site->home) < VERTEX_REACH) {
                UpdateSite(site);
            }
        }
    }
}

// Find a long horizontal edge near the top of each house once. Chimneys
// and aerials are too short to walk on.
typedef struct {
    int model;
    Vec3 center;
    float width;
} Ridge;

static void FindRidge(void *data, const char *material, const FieldLandPoint triangle[3])
{
    Ridge *ridge = data;
    for (int i = 0; i < 3; i++) {
        FieldLandPoint a = triangle[i], b = triangle[(i + 1) % 3];
        float width = fabsf(a.x - b.x);
        if (width < 24 || fabsf(a.y - b.y) > 0.1f || fabsf(a.z - b.z) > 0.1f || a.y < 20) {
            continue;
        }
        if (a.y > ridge->center.y || (a.y == ridge->center.y && width > ridge->width)) {
            ridge->width = width;
            ridge->center = (Vec3) { (a.x + b.x) / 2, a.y, a.z };
        }
    }
}

void FieldWildlife_Home(int modelID, const NNSG3dResMdl *model, const VecFx32 *position, const VecFx32 *scale)
{
    if (!sWildlife.field || sWildlife.roofCount >= NELEMS(sWildlife.roofs)) {
        return;
    }
    u32 key = PlaceKey(position->x / FX32_ONE, position->z / FX32_ONE);
    if (sWildlife.debug ? sWildlife.debug != SPECIES_GLAMEOW : Random(key, 5) > 0.23f) {
        return;
    }
    static Ridge cache[24];
    static int next;
    Ridge *ridge = NULL;
    for (int i = 0; i < NELEMS(cache); i++) {
        if (cache[i].model == modelID) {
            ridge = &cache[i];
            break;
        }
    }
    if (!ridge) {
        ridge = &cache[next];
        next = (next + 1) % NELEMS(cache);
        *ridge = (Ridge) { .model = modelID };
        FieldLandModel_VisitProp(model, FindRidge, ridge);
    }
    if (ridge->width > 0) {
        Vec3 p = {
            (position->x + scale->x * ridge->center.x) / FX32_ONE,
            (position->y + scale->y * ridge->center.y) / FX32_ONE,
            (position->z + scale->z * ridge->center.z) / FX32_ONE,
        };
        sWildlife.roofs[sWildlife.roofCount++] = (Roof) { p, ridge->width * scale->x / (2 * FX32_ONE) - 6, key };
    }
}

static void DrawTown(const VecFx32 *lights, const u8 *kinds, int count)
{
    for (int i = 0; i < sWildlife.roofCount; i++) {
        const Roof *roof = &sWildlife.roofs[i];
        Vec3 p = roof->center;
        float t = fmodf(sWildlife.time + 16 * Random(roof->key, 7), 16);
        BOOL right = t < 8;
        float u = fmodf(t, 8);
        p.x += roof->radius * (right ? 1 : -1) * (2 * Smooth(0, 5, u) - 1);
        int pose = u < 5 ? SIDE + ((int)(t * 6) & 1) : FRONT;
        Animal(SPECIES_GLAMEOW, p, pose, right, 0, FALSE, u < 5 ? "patrol" : "watch");
    }
    if (!sWildlife.night || (sWildlife.debug && sWildlife.debug != SPECIES_DUSTOX)) {
        return;
    }
    for (int i = 0; i < count; i++) {
        if (kinds[i] != FIELD_LIGHT_STREET) {
            continue;
        }
        Vec3 lamp = { lights[i].x / (float)FX32_ONE, lights[i].y / (float)FX32_ONE, lights[i].z / (float)FX32_ONE };
        u32 key = PlaceKey((int)lamp.x, (int)lamp.z);
        if (!sWildlife.debug && Random(key, 6) > 0.36f) {
            continue;
        }
        float t = 1.8f * sWildlife.time + TAU * Random(key, 7);
        Vec3 p = { lamp.x + 14 * cosf(t), lamp.y - 6 + 5 * sinf(2.5f * t), lamp.z + 11 * sinf(t) };
        Animal(SPECIES_DUSTOX, p, FRONT + ((int)(t * 6) & 1), FALSE, 0, FALSE, "circle");
    }
}

static BOOL LaneTile(int x, int z, BOOL sea, float *height)
{
    FieldSystem *field = sWildlife.field;
    u8 tile = TileBehavior(field, x, z);
    if (sea) {
        for (int i = -2; i <= 2; i++) {
            if (!Water(TileBehavior(field, x, z + i))) {
                return FALSE;
            }
        }
        *height = FIELD_SEA_LEVEL;
        return TRUE;
    }
    return (tile == TILE_BEHAVIOR_NONE || tile == TILE_BEHAVIOR_TALL_GRASS || tile == TILE_BEHAVIOR_VERY_TALL_GRASS)
        && Open(field, x, z) && !ObjectNear(field, x * 16 + 8, z * 16 + 8, 13)
        && GroundHeight(field, x * 16 + 8, z * 16 + 8, sWildlife.player.y, height);
}

static void StartCrossing(BOOL calm)
{
    BOOL sea = sWildlife.coast;
    int debug = sWildlife.debug;
    int species = sea ? SPECIES_MANTINE : SPECIES_PONYTA;
    u32 key = sWildlife.seed ^ (u32)(sWildlife.time / 30) * 0x85ebca6bu;
    sWildlife.nextPass = sWildlife.time + (debug ? 12 : 30);
    if (sea) {
        if (debug == SPECIES_WAILORD || (!debug && Random(key, 1) < 0.06f)) {
            species = SPECIES_WAILORD;
        }
    } else if (!calm || sWildlife.night || sWildlife.region != FIELD_ATMOSPHERE_PLAIN || MapHeader_IsTown(sWildlife.map)) {
        return;
    }
    if (debug ? species != debug : Random(key, 2) > 0.36f) {
        return;
    }
    int cx = (int)(sWildlife.player.x / 16), cz = (int)(sWildlife.player.z / 16);
    int sign = Random(key, 3) < 0.5f ? 1 : -1;
    // Keep an unbroken level lane. A herd needs grass and enough separation
    // from the player. A passing shadow needs a wide strip of open water.
    int best = 0;
    for (int dz = -6; dz <= 6; dz++) {
        if (!sea && abs(dz) < 3) {
            continue;
        }
        float level = 0;
        int n = 0, grass = 0;
        for (int x = cx - 16; x <= cx + 16; x++) {
            float y;
            if (!LaneTile(x, cz + dz, sea, &y)) {
                n = grass = 0;
                continue;
            }
            if (fabsf(level - y) > 0.5f) {
                n = grass = 0;
            }
            level = y;
            n++;
            grass += TileBehavior(sWildlife.field, x, cz + dz) != TILE_BEHAVIOR_NONE;
            int score = n - abs(dz) - abs(2 * (x - cx) - n) / 2;
            if (n >= 11 && (sea || grass >= 2) && score > best) {
                best = score;
                int margin = sea ? 3 : 0;
                int start = sign > 0 ? x - n + 1 + margin : x - margin;
                sWildlife.pass = (Crossing) { species, sign, sWildlife.time, (n - 1 - margin * 2) * 16, { start * 16 + 8, level, (cz + dz) * 16 + 8 } };
            }
        }
    }
}

static void DrawCrossing(BOOL calm)
{
    Crossing *pass = &sWildlife.pass;
    if (!pass->species && sWildlife.time >= sWildlife.nextPass) {
        StartCrossing(calm);
    }
    if (!pass->species) {
        return;
    }
    float age = sWildlife.time - pass->start;
    BOOL herd = pass->species == SPECIES_PONYTA;
    float along = age * (herd ? 96 : 26);
    if (along > pass->length + (herd ? 71 : 0)) {
        pass->species = SPECIES_NONE;
        return;
    }
    if (herd) {
        for (int i = 0; i < 3; i++) {
            float d = along - i * 31 - (i == 2 ? 9 : 0);
            if (d < 0 || d > pass->length) {
                continue;
            }
            Vec3 p = pass->from;
            p.x += pass->sign * d;
            p.z += (i - 1) * 4;
            float beat = 3.2f * age + 0.4f * i;
            float lift = 4 * fabsf(sinf(beat * TAU / 2));
            float hide = 1 - Smooth(0, 22, fminf(d, pass->length - d));
            if (Wildlife_Visible(p)) {
                DrawFootShadow(&sWildlife.view, p, lift, 40 + i);
                for (int j = 0; j < 3; j++) {
                    float u = fmodf(beat + j / 3.0f, 1);
                    Vec3 dust = { p.x - pass->sign * 18 * u, p.y + 2 + 5 * u, p.z };
                    Wildlife_Puff(dust, 3 + u * 5, 0.6f * (1 - u), GX_RGB(28, 23, 16));
                }
                p.y += lift;
                Animal(SPECIES_PONYTA, p, SIDE + ((int)(beat * 2) & 1), pass->sign > 0, hide, FALSE, "gallop");
            }
        }
    } else {
        Vec3 p = pass->from;
        p.x += pass->sign * along;
        float fade = Smooth(0, 40, fminf(along, pass->length - along));
        BOOL whale = pass->species == SPECIES_WAILORD;
        Silhouette(pass->species, p, (whale ? SIDE : 0) + ((int)(age * 1.5f) & 1), pass->sign, whale ? 100 : 72, fade * 0.46f, "glide");
        if (!whale) {
            for (int i = 0; i < 2; i++) {
                Vec3 fish = { p.x - pass->sign * (24 + 6 * i), p.y, p.z + (i ? -17 : 17) + 3 * sinf(3 * age) };
                Silhouette(SPECIES_REMORAID, fish, SIDE + ((int)(age * 5) & 1), pass->sign, 16, fade * 0.52f, "escort");
            }
        }
    }
}

int FieldWildlife_Draw(BOOL calm, int weather, const VecFx32 *lights, const u8 *kinds, int count)
{
    if (!sWildlife.field) {
        return 0;
    }
    sWildlife.view = BeginSpriteView(sWildlife.field);
    WildlifeFrame frame = {
        .field = sWildlife.field,
        .view = &sWildlife.view,
        .map = sWildlife.map,
        .weather = weather,
        .partner = sWildlife.partner,
        .region = sWildlife.region,
        .debug = sWildlife.debug,
        .seed = sWildlife.seed,
        .facing = PlayerAvatar_GetFacingDir(sWildlife.field->playerAvatar),
        .avatar = PlayerAvatar_GetPlayerState(sWildlife.field->playerAvatar),
        .night = sWildlife.night,
        .calm = calm,
        .cave = sWildlife.cave,
        .player = sWildlife.player,
        .motion = sWildlife.motion,
        .time = sWildlife.time,
        .delta = sWildlife.delta,
        .speed = sWildlife.speed,
        .still = sWildlife.still,
    };
    if (!FieldWildlife_Interior(frame.map)) {
        DrawSites();
        if (calm) {
            DrawTown(lights, kinds, count);
        }
        DrawCrossing(calm);
    }
    WildlifeRoutines_Draw(&frame);
    WildlifeEncounters_Draw(&frame);
    EndWorldParticles();
    return sWildlife.count;
}
