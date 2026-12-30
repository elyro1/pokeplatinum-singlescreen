#include <stdlib.h>
#include <string.h>

#include "constants/charcode.h"
#include "constants/overworld_weather.h"
#include "constants/species.h"
#include "generated/map_headers.h"
#include "generated/pokemon_types.h"

#include "field_wildlife_internal.h"
#include "narc.h"
#include "overworld_pokemon.h"
#include "pokedex_data_index.h"
#include "pokemon.h"
#include "save_player.h"
#include "trainer_info.h"

// Scene positions are in world units. A site is retained while it is in view.
typedef struct {
    Vec3 home, target;
    BOOL active, partnerTurn;
    float search, age, alarm, phase, blend;
    int direction;
    u32 key;
    WildlifeGroup group;
} Encounter;

static struct {
    Encounter spirit, snow, berry, shore, sand, glyphs, sky;
    Vec3 trail[8], copy;
    int steps, partner, berryPartner, initial, shelterSpecies, height;
    float reveal, nextCopy, nextCloud;
    BOOL copying, psychic;
} sScenes;

void WildlifeEncounters_Reset(void)
{
    memset(&sScenes, 0, sizeof(sScenes));
    sScenes.initial = -1;
}

static BOOL Partner(const WildlifeFrame *v, Vec3 *p)
{
    if (!v->partner) {
        return FALSE;
    }
    MapObject *object = OverworldPokemon_GetObject(v->field, FollowingPokemon_GetHandle(v->field));
    if (!object) {
        return FALSE;
    }
    VecFx32 pos;
    MapObject_GetPosPtr(object, &pos);
    Vec3 buddy = { pos.x / (float)FX32_ONE, pos.y / (float)FX32_ONE, pos.z / (float)FX32_ONE };
    if (Range(buddy, v->player) >= 70) {
        return FALSE;
    }
    *p = buddy;
    return TRUE;
}

static void Steps(int species, Vec3 p, int dir, float time, float scale, const char *action)
{
    int step = time > 0 ? (int)(time * 7) & 1 : 0;
    Wildlife_Sprite(species, p, Pose(dir) + step, dir == DIR_EAST, 0, scale, 0, action);
}

static void Burst(Vec3 p, float t, GXRgb color)
{
    if (t < 0 || t >= 1) {
        return;
    }
    for (int i = 0; i < 9; i++) {
        float a = i * TAU / 9;
        Vec3 q = Offset(p, cosf(a) * t * 20, 7 + sinf(a) * t * 18 + t * 7, 4);
        Wildlife_Puff(q, 9 - 6 * t, 1 - t, color);
    }
}

static BOOL Walkable(const WildlifeFrame *v, Vec3 *p)
{
    return FloorAt(v, p) && !ObjectNear(v->field, p->x, p->z, 10);
}

static BOOL OnWater(const WildlifeFrame *v, Vec3 p)
{
    return WaterTile(TileBehavior(v->field, (int)floorf(p.x / 16), (int)floorf(p.z / 16)));
}

static BOOL SuitableSite(const WildlifeFrame *v, int species, Vec3 *p, Vec3 *target)
{
    int x = (int)floorf(p->x / 16), z = (int)floorf(p->z / 16);
    u8 tile = TileBehavior(v->field, x, z);
    if (tile == 255) {
        return FALSE;
    }
    if (species == SPECIES_MISDREAVUS) {
        return WaterTile(tile) && OnWater(v, Offset(*p, 0, 0, 16))
            && OnWater(v, Offset(*p, 16, 0, 0)) && OnWater(v, Offset(*p, -16, 0, 0))
            && GroundHeight(v->field, p->x, p->z, v->player.y, &p->y);
    }
    if (!Walkable(v, p)) {
        return FALSE;
    }
    if (species == SPECIES_BUIZEL) {
        for (int i = 0; i < 4; i++) {
            Vec3 dir = Direction((int[]) { DIR_EAST, DIR_WEST, DIR_SOUTH, DIR_NORTH }[i]);
            int j;
            for (j = 1; j <= 4; j++) {
                if (!OnWater(v, Offset(*p, j * dir.x * 16, 0, j * dir.z * 16))) {
                    break;
                }
            }
            if (j == 5) {
                *target = Offset(*p, dir.x * 60, 0, dir.z * 60);
                if (GroundHeight(v->field, target->x, target->z, p->y, &target->y) && fabsf(target->y - p->y) < 24) {
                    return TRUE;
                }
            }
        }
        return FALSE;
    }
    if (species == SPECIES_SPHEAL) {
        float last = p->y + 9;
        for (int j = -4; j <= 4; j++) {
            Vec3 q = Offset(*p, j * 16, 0, j * 3);
            if (!Walkable(v, &q) || q.y > last + 0.1f) {
                return FALSE;
            }
            last = q.y;
        }
    }
    if (species == SPECIES_CACNEA || species == SPECIES_KECLEON) {
        for (int j = -1; j <= 1; j++) {
            Vec3 q = Offset(*p, 16 * j, 0, 0);
            if (!Walkable(v, &q)) {
                return FALSE;
            }
        }
    }
    return TRUE;
}

static BOOL SiteFor(const WildlifeFrame *v, Encounter *e, int species)
{
    if (!e->active || Range(v->player, e->home) > 196) {
        if (v->time < e->search) {
            return FALSE;
        }
        *e = (Encounter) { .search = v->time + 1, .alarm = -10, .direction = v->facing };
        float best = 140;
        for (int dz = -6; dz <= 6; dz++) {
            for (int dx = -8; dx <= 8; dx++) {
                int x = (int)floorf(v->player.x / 16) + dx;
                int z = (int)floorf(v->player.z / 16) + dz;
                Vec3 p = { x * 16 + 8, v->player.y, z * 16 + 8 }, other = { 0 };
                float score = hypotf(dx, dz) * 16;
                if (species == SPECIES_SPHEAL) {
                    score = hypotf(dx, dz + 3) * 16;
                } else if (species == SPECIES_CACNEA || species == SPECIES_KECLEON) {
                    score = hypotf(dx + 4, dz) * 16;
                } else if (species == SPECIES_BUIZEL) {
                    score = 16 * (fabsf(hypotf(dx, dz) - 3.5f) + 0.6f * fabsf(dz));
                } else if (species == SPECIES_MISDREAVUS) {
                    // Leave a clear line of sight between the trainer and the rising spirit.
                    score = hypotf(abs(dx) - 2, dz) * 16;
                }
                if (score >= best || !SuitableSite(v, species, &p, &other)) {
                    continue;
                }
                e->home = p;
                e->target = other;
                e->active = TRUE;
                e->key = v->seed ^ ((u32)x * 73 + (u32)z * 961);
                best = score;
            }
        }
    }
    e->age += v->delta;
    return e->active;
}

static void Leave(const WildlifeFrame *v, Encounter *e, float seconds)
{
    e->active = FALSE;
    e->search = v->time + seconds;
}

// Follow actual positions, including corners. A hidden or recalled partner ends the disguise.
static void Impostor(const WildlifeFrame *v)
{
    Vec3 buddy;
    if (!Partner(v, &buddy) || v->partner == SPECIES_DITTO || v->time < sScenes.nextCopy) {
        sScenes.steps = 0;
        sScenes.copying = FALSE;
        return;
    }
    Vec3 *trail = sScenes.trail;
    if (!sScenes.steps || Range(buddy, trail[0]) > 48 || v->partner != sScenes.partner) {
        sScenes.steps = 1;
        sScenes.partner = v->partner;
        sScenes.copying = FALSE;
        sScenes.reveal = 0;
        trail[0] = buddy;
        return;
    }
    if (Range(buddy, trail[0]) >= 3.9f) {
        memmove(&trail[1], &trail[0], sizeof(sScenes.trail) - sizeof(Vec3));
        trail[0] = buddy;
        if (sScenes.steps < NELEMS(sScenes.trail)) {
            sScenes.steps++;
        }
    }
    if (sScenes.steps < 6) {
        return;
    }
    if (!sScenes.copying) {
        sScenes.copy = trail[5];
        sScenes.copying = TRUE;
    }
    Vec3 *copy = &sScenes.copy;
    if (!sScenes.reveal) {
        *copy = WalkToward(*copy, trail[5], v->delta * 125);
        if (Range(*copy, v->player) < 12 || Range(*copy, buddy) < 10) {
            return;
        }
        if (v->still > 1.3f) {
            FollowingPokemon_Glance(v->field, Face(buddy, *copy));
        }
        if (v->still > 3.6f) {
            sScenes.reveal = v->time;
        }
    }
    float age = sScenes.reveal ? v->time - sScenes.reveal : -1;
    int dir = Face(*copy, buddy);
    if (age < 0) {
        OverworldPokemonAppearance appearance;
        if (!FollowingPokemon_VisibleAppearance(v->field, &appearance)) {
            return;
        }
        if (v->speed > 8 && fmodf(v->time, 2.4f) < 0.13f) {
            Steps(SPECIES_DITTO, *copy, dir, v->time, 0.92f, "slip");
        } else {
            int frame = v->speed > 8 ? (int)(v->time * 8) & 1 : 0;
            WildlifePortrait look = {
                .appearance = appearance,
                .size = 1,
                .pose = Pose(dir) + frame,
                .right = dir == DIR_EAST,
                .opacity = 1,
            };
            Vec3 p = *copy;
            if (v->still > 1.3f) {
                p.x += 1.4f * sinf(29 * v->time);
            }
            Wildlife_Portrait(look, p, v->still > 1.3f ? "caught" : "disguise");
        }
        return;
    }
    if (age > 3) {
        sScenes.nextCopy = v->time + 50;
        sScenes.copying = FALSE;
        sScenes.steps = 0;
        return;
    }
    Burst(*copy, age * 1.9f, GX_RGB(31, 21, 31));
    float run = Smooth(0.9f, 3, age);
    Vec3 away = Direction(dir);
    Vec3 next = Offset(*copy, -away.x * v->delta * 41, 0, -away.z * v->delta * 41);
    if (run > 0 && FloorAt(v, &next)) {
        *copy = next;
    }
    Vec3 p = *copy;
    p.y += 6 * fabsf(sinf(run * TAU * 3));
    int pose = run > 0 ? Pose(Face(buddy, *copy)) + ((int)(age * 9) & 1) : FRONT;
    Wildlife_Sprite(SPECIES_DITTO, p, pose, dir == DIR_WEST, Smooth(0.6f, 1, run), 1, 0.11f * sinf(15 * age), run > 0 ? "flee" : "reveal");
}

// The image on the canal lies on the water plane until the ghost climbs out of it.
static void Reflection(const WildlifeFrame *v)
{
    Encounter *e = &sScenes.spirit;
    if (!SiteFor(v, e, SPECIES_MISDREAVUS) || Range(e->home, v->player) > 102) {
        return;
    }
    if (e->direction != v->facing) {
        e->direction = v->facing;
        e->alarm = v->time;
        e->phase = 0;
    }
    float show = Smooth(0.85f, 1.65f, v->time - e->alarm);
    if (v->speed > 12) {
        e->phase = 0;
    } else {
        e->phase += v->delta;
    }
    float rise = Smooth(4, 6, e->phase);
    float vanish = Smooth(8, 10, e->phase);
    Vec3 p = Offset(e->home, 3 * sinf(2 * v->time), 1.2f, 0);
    if (e->phase < 0.5f) {
        e->blend = (p.x < v->player.x ? -1 : 1) * fmaxf(0, 25 - fabsf(p.x - v->player.x));
    }
    Vec3 buddy;
    if (e->phase > 2.4f && e->phase < 7 && Partner(v, &buddy)) {
        FollowingPokemon_Glance(v->field, Face(buddy, p));
    }
    WildlifePortrait ghost = {
        .appearance.species = SPECIES_MISDREAVUS,
        .pose = FRONT + ((int)(v->time * 4) & 1),
        .size = 1.13f,
        .opacity = show * (0.86f - 0.59f * rise) * (1 - vanish),
        .reflection = TRUE,
    };
    Wildlife_Puff(Offset(p, 0, 0.3f, 9), 19, ghost.opacity * 0.40f, GX_RGB(16, 11, 31));
    Wildlife_Portrait(ghost, p, "reflection");
    if (rise > 0) {
        p.x += rise * e->blend;
        p.y += rise * (28 + 4 * sinf(5 * v->time)) + 34 * vanish;
        ghost.reflection = FALSE;
        ghost.opacity = show * rise * (1 - vanish);
        ghost.tilt = 0.15f * sinf(4 * v->time);
        Wildlife_Portrait(ghost, p, "surface");
        Wildlife_Puff(Offset(p, 0, 9, -1), 22, ghost.opacity * 0.46f, GX_RGB(23, 9, 31));
    }
    if (vanish >= 1) {
        Leave(v, e, 45);
    }
}

static void Snowballs(const WildlifeFrame *v)
{
    Encounter *e = &sScenes.snow;
    if (!SiteFor(v, e, SPECIES_SPHEAL)) {
        return;
    }
    float d = Range(e->home, v->player);
    BOOL startled = v->speed > 8 && d < 96;
    if (startled) {
        e->alarm = v->time;
    }
    float since = v->time - e->alarm;
    Wildlife_Confidence(&e->group, SPECIES_SPHEAL, e->key, 3, d, startled);
    BOOL stop = e->alarm >= 0 && since < 8;
    e->phase += v->delta * (stop ? 1 - Smooth(0, 0.46f, since) : 1);
    float lead = -64 + e->phase * (19 + e->phase);
    if (lead > 124) {
        Leave(v, e, 34);
        return;
    }
    for (int i = 0; i < 3; i++) {
        WildlifeMood m = e->group.member[i];
        float x = lead - i * 22;
        float skid = stop ? Smooth(0, 0.55f, since) * (1 - Smooth(7.5f, 8, since)) : 0;
        x += i * 4 * skid;
        float bump = stop ? sinf(9 * since - i) * (1 - Smooth(0.4f, 1.9f, since)) : 0;
        Vec3 p = Offset(e->home, x + 3 * bump, 0, x * 3 / 16 + i * 2);
        if (!FloorAt(v, &p)) {
            continue;
        }
        float roll = -(x + 64) / 9;
        float approach = 0, turn = 0;
        if (stop) {
            Vec3 target = Offset(v->player, (1 - i) * 21, 0, -13 - (i == 1 ? 8 : 0));
            approach = Smooth(0.20f, 0.75f, m.confidence) * Smooth(0.6f, 1.5f, since) * (1 - Smooth(6.6f, 8, since));
            Vec3 q = Mix(p, target, approach);
            if (FloorAt(v, &q)) {
                turn = copysignf(TAU * approach, p.x - target.x);
                p = q;
            } else {
                approach = 0;
            }
        }
        if (fabsf(p.x - e->home.x) > 74) {
            continue;
        }
        if (stop && since < 0.78f) {
            Burst(p, since / 0.78f, GX_RGB(26, 30, 31));
        }
        float settle = stop ? Smooth(0.4f, 1.2f, since) * (1 - Smooth(7.5f, 8, since)) : 0;
        float tilt = (1 - settle) * remainderf(roll, TAU) + turn + bump * 0.46f + settle * 0.1f * sinf(v->time * 4 + i);
        float fade = 1 - Smooth(56, 74, fabsf(p.x - e->home.x));
        p.y += 10 + 3 * fabsf(bump);
        WildlifePortrait spheal = {
            .appearance.species = SPECIES_SPHEAL,
            .right = TRUE,
            .centered = TRUE,
            .opacity = fade,
            .size = 0.94f,
            .pose = settle > 0.8f ? FRONT : SIDE,
            .tilt = tilt,
        };
        Wildlife_Portrait(spheal, p, !stop ? "roll" : approach > 0.2f ? "nuzzle"
                : since < 1                                           ? "brake"
                                                                      : "rest");
    }
}

static void Berry(const WildlifeFrame *v, Vec3 p, float size)
{
    if (!Wildlife_Visible(p) || size <= 0.03f) {
        return;
    }
    const SpriteView *view = v->view;
    BeginSprite();
    for (int i = -3; i <= 3; i++) {
        float width = size * (abs(i) == 3 ? 2 : 3.5f);
        G3_Color(i < -1 ? GX_RGB(20, 3, 5) : GX_RGB(31, 7, 9));
        FacingRun(view, p, -width, i, 2 * width, 1);
    }
    G3_Color(GX_RGB(31, 25, 16));
    FacingRun(view, p, -2, 1, 2, 1.4f);
    G3_Color(GX_RGB(12, 27, 4));
    FacingRun(view, p, -3, 4, 3, 1);
    FacingRun(view, p, 0, 3, 3, 1);
    G3_End();
}

static void Camouflage(const WildlifeFrame *v)
{
    Encounter *e = &sScenes.berry;
    if (!SiteFor(v, e, SPECIES_KECLEON)) {
        return;
    }
    if (v->partner != sScenes.berryPartner) {
        sScenes.berryPartner = v->partner;
        sScenes.psychic = v->partner && v->partner <= SPECIES_ARCEUS
            && (SpeciesData_GetSpeciesValue(v->partner, SPECIES_DATA_TYPE_1) == TYPE_PSYCHIC
                || SpeciesData_GetSpeciesValue(v->partner, SPECIES_DATA_TYPE_2) == TYPE_PSYCHIC);
    }
    float d = Range(e->home, v->player);
    if (v->speed > 8 && d < 83 && e->phase < 6) {
        e->alarm = v->time;
        e->phase = 0;
    }
    BOOL freeze = v->time - e->alarm < 1 || (d < 70 && e->alarm >= 0);
    if (d < 110 && v->still > 0.4f) {
        e->phase += v->delta;
    }
    if (!freeze && e->phase < 3) {
        e->blend += v->delta;
    }
    float t = e->phase + (sScenes.psychic ? 2 : 0);
    int dir = cosf(e->blend * 1.25f) > 0 ? DIR_EAST : DIR_WEST;
    Vec3 p = Offset(e->home, 15 * sinf(e->blend * 1.25f), 0, 0);
    float reveal = Smooth(2.6f, 5.2f, t);
    float bite = Smooth(6, 6.35f, t);
    int pose = t > 5.4f ? FRONT : SIDE + ((int)(e->blend * 6) & 1);
    WildlifePortrait lizard = {
        .appearance.species = SPECIES_KECLEON,
        .pose = pose,
        .right = dir == DIR_EAST,
        .opacity = reveal * (1 - Smooth(8, 9, t)),
        .size = 1,
        .tilt = bite * 0.1f * sinf(17 * t),
    };
    Wildlife_Portrait(lizard, p, bite > 0 ? "chew" : reveal > 0.85f ? "visible"
                                                                    : "camouflage");
    if (bite < 1) {
        float offset = (dir == DIR_EAST ? 9 : -9) * (1 - Smooth(5.1f, 5.55f, t));
        Vec3 fruit = Offset(p, offset, 11 + 3 * bite + 1.5f * sinf(e->blend * 8), 6);
        Berry(v, fruit, 1 - bite);
    }
    if (t >= 9) {
        Leave(v, e, 42);
    }
}

static void Ripple(const WildlifeFrame *v, Vec3 point, float t)
{
    if (t <= 0 || t >= 1 || !Wildlife_Visible(point)) {
        return;
    }
    BeginLayer(0.85f * (1 - t), GX_RGB(24, 30, 31));
    for (int j = 0; j < 16; j++) {
        float a = j * TAU / 16;
        Vec3 p = Offset(point, cosf(a) * t * 9, 1.4f, sinf(a) * t * 9);
        WorldQuad(&v->view->origin, p, (Vec3) { -sinf(a) * t * 2.2f, 0, cosf(a) * t * 2.2f }, (Vec3) { cosf(a), 0, sinf(a) });
    }
    G3_End();
}

static void Skipping(const WildlifeFrame *v)
{
    Encounter *e = &sScenes.shore;
    if (!SiteFor(v, e, SPECIES_BUIZEL)) {
        return;
    }
    float d = Range(e->home, v->player);
    if (v->speed > 8 && d < 85) {
        e->alarm = v->time;
    }
    Vec3 buddy;
    BOOL pair = (v->partner == SPECIES_BUIZEL || v->partner == SPECIES_FLOATZEL) && Partner(v, &buddy);
    BOOL startled = e->alarm > 0 && d < 96 && v->time - e->alarm < (pair ? 2 : 3.8f);
    const float period = 3.35f;
    float t = fmodf(e->phase, period);
    // Choose the thrower during the wind-up. A partner appearing mid-flight cannot steal the pebble.
    if (t < 0.32f) {
        e->partnerTurn = pair && ((int)(e->phase / period) & 1) && Range(buddy, e->home) < 84;
    }
    if (!startled || t < 0.85f || (t > 0.95f && t < 2.68f)) {
        e->phase += v->delta;
    }
    BOOL wait = startled && (t <= 0.95f || t >= 2.68f);
    BOOL other = pair && e->partnerTurn;
    Vec3 hand = other ? buddy : e->home;
    int dir = Face(e->home, e->target);
    if (other) {
        FollowingPokemon_Glance(v->field, Face(buddy, e->target));
        dir = Face(e->home, buddy);
    }
    if (wait) {
        dir = Face(e->home, v->player);
    }
    float toss = !other && !wait ? sinf(Smooth(0.73f, 1.18f, t) * TAU) : 0;
    float pick = !other && !wait ? sinf(Smooth(0.10f, 0.57f, t) * TAU / 2) : 0;
    Vec3 buizel = Offset(e->home, 0, 3 * fmaxf(0, -toss), 0);
    int pose = Pose(dir) + (pick > 0.3f || fabsf(toss) > 0.3f);
    float tilt = (dir == DIR_EAST ? 1 : -1) * (0.32f * toss - 0.42f * pick);
    const char *action = wait ? "pause" : other ? "partner"
        : t < 0.9f                              ? "pickup"
                                                : "skip";
    Wildlife_Sprite(SPECIES_BUIZEL, buizel, pose, dir == DIR_EAST, 0, 1, tilt, action);
    if (wait || t < 0.32f || t > 3.08f) {
        return;
    }
    Vec3 aim = Direction(Face(hand, e->target));
    Vec3 stone = Offset(hand, aim.x * 9, 3 + Smooth(0.3f, 0.8f, t) * 9, aim.z * 9 + 3);
    const float hits[] = { 0.96f, 1.55f, 2.02f, 2.37f, 2.64f };
    for (int j = 1; j < NELEMS(hits); j++) {
        Vec3 impact = Mix(e->home, e->target, 0.10f + j * 0.225f);
        impact.y = e->target.y + 1;
        float u = (t - hits[j - 1]) / (hits[j] - hits[j - 1]);
        if (u >= 1) {
            Ripple(v, impact, (t - hits[j]) * 2.1f);
            stone = impact;
        } else if (u >= 0) {
            stone = Mix(stone, impact, u);
            stone.y += (j == 1 ? 17 : 14 - 2 * j) * 4 * u * (1 - u);
        }
    }
    if (t < hits[4] && Wildlife_Visible(stone)) {
        BeginSprite();
        G3_Color(GX_RGB(6, 8, 12));
        FacingRun(v->view, stone, -2.6f, 0, 5.2f, 1);
        G3_Color(GX_RGB(27, 26, 22));
        FacingRun(v->view, stone, -2, 1, 4, 1);
        G3_End();
    }
}

static void Shelter(const WildlifeFrame *v)
{
    Encounter *e = &sScenes.sand;
    if (!SiteFor(v, e, SPECIES_CACNEA)) {
        return;
    }
    Vec3 shelter = v->player, buddy;
    BOOL large = FALSE;
    if (Partner(v, &buddy)) {
        if (v->partner != sScenes.shelterSpecies) {
            sScenes.shelterSpecies = v->partner;
            // Member zero is the Pokédex table of heights in decimetres.
            if (v->partner <= SPECIES_ARCEUS) {
                NARC_ReadFromMemberByIndexPair(&sScenes.height, Pokedex_Data_NARC_Index(), 0, v->partner * sizeof(int), sizeof(int));
            } else {
                sScenes.height = 0;
            }
        }
        large = sScenes.height >= 16;
        if (large) {
            shelter = buddy;
        }
    }
    float d = Range(e->home, shelter);
    BOOL flinch = v->speed > 8 && d < 82;
    if (flinch) {
        e->alarm = v->time;
    }
    Wildlife_Confidence(&e->group, SPECIES_CACNEA, e->key, 3, d, flinch);
    for (int i = 0; i < 3; i++) {
        WildlifeMood m = e->group.member[i];
        float age = e->age + 1.57f * i;
        float gust = Smooth(0.15f, 0.85f, fmodf(age, 5));
        float wobble = 0.23f * sinf(6 * age) - 0.18f;
        float tumble = i == 1 ? 0 : gust * TAU;
        float away = (1 - Smooth(0.2f, 2, v->time - e->alarm)) * 13;
        Vec3 p = Offset(e->home, (i - 1) * 19 + 6 * sinf(age * 1.26f) - away, 0, i == 1 ? 0 : 7);
        float huddle = Smooth(0.30f, 0.92f, m.confidence) * Smooth(0.5f, 2, v->time - e->alarm);
        if (!large && i != 2) {
            huddle *= 0.18f;
        }
        // Dust travels from right to left. Stand in the lee of the larger silhouette.
        Vec3 q = Offset(shelter, -20 - 18 * (2 - i), 0, i == 1 ? 5 : 0);
        if (large && v->player.x < shelter.x && fabsf(v->player.z - shelter.z) < 14) {
            q.z += 18;
        }
        Vec3 near = Mix(p, q, huddle);
        if (FloorAt(v, &near)) {
            p = near;
        } else if (!FloorAt(v, &p)) {
            continue;
        }
        p.y += 10 + (1 - huddle) * fabsf(sinf(6 * age)) * 3;
        WildlifePortrait cactus = {
            .appearance.species = SPECIES_CACNEA,
            .pose = huddle > 0.88f ? FRONT : SIDE + ((int)(v->time * 6) & 1),
            .centered = TRUE,
            .right = TRUE,
            .opacity = 1,
            .size = 0.88f,
            .tilt = wobble * (1 - huddle) + (gust < 1 ? tumble : 0),
        };
        Wildlife_Portrait(cactus, p, huddle > 0.82f ? "shelter" : away > 0 ? "shuffle"
                : gust > 0 && gust < 1 && i != 1                           ? "tumble"
                                                                           : "brace");
    }
}

// Five rows of five possible positions, read from the trainer's first letter.
static const u8 sLetters[26][5] = {
    { 14, 17, 31, 17, 17 },
    { 30, 17, 30, 17, 30 },
    { 15, 16, 16, 16, 15 },
    { 30, 17, 17, 17, 30 },
    { 31, 16, 30, 16, 31 },
    { 31, 16, 30, 16, 16 },
    { 15, 16, 23, 17, 15 },
    { 17, 17, 31, 17, 17 },
    { 14, 4, 4, 4, 14 },
    { 7, 2, 2, 18, 12 },
    { 17, 18, 28, 18, 17 },
    { 16, 16, 16, 16, 31 },
    { 17, 27, 21, 17, 17 },
    { 17, 25, 21, 19, 17 },
    { 14, 17, 17, 17, 14 },
    { 30, 17, 30, 16, 16 },
    { 14, 17, 17, 19, 15 },
    { 30, 17, 30, 18, 17 },
    { 15, 16, 14, 1, 30 },
    { 31, 4, 4, 4, 4 },
    { 17, 17, 17, 17, 14 },
    { 17, 17, 17, 10, 4 },
    { 17, 17, 21, 27, 17 },
    { 17, 10, 4, 10, 17 },
    { 17, 10, 4, 4, 4 },
    { 31, 2, 4, 8, 31 },
};

static void Inscriptions(const WildlifeFrame *v)
{
    Encounter *e = &sScenes.glyphs;
    Vec3 stone = { 5 * 16 + 8, v->player.y, 2 * 16 + 1 };
    if (Range(v->player, stone) > 144 || v->time < e->search) {
        return;
    }
    if (!e->active) {
        e->active = TRUE;
        e->age = 0;
        e->phase = 0;
        charcode_t ch = TrainerInfo_Name(SaveData_GetTrainerInfo(v->field->saveData))[0];
        sScenes.initial = ch >= CHAR_A && ch <= CHAR_Z ? ch - CHAR_A : ch >= CHAR_a && ch <= CHAR_z ? ch - CHAR_a
                                                                                                    : -1;
    }
    e->age += v->delta;
    if (v->speed > 8 || Range(v->player, stone) > 85) {
        e->phase = 0;
    } else {
        e->phase += v->delta;
    }
    float t = e->phase;
    BOOL spell = sScenes.initial >= 0 && (v->debug || Random(v->seed, 87) < 0.1f);
    float gather = spell ? Smooth(6.7f, 8.5f, t) : 0;
    float back = Smooth(11.4f, 13.4f, t);
    int index = 0;
    for (int j = 0; j < 25; j++) {
        int col = j % 5, row = j / 5;
        if (spell ? !(sLetters[sScenes.initial][row] & (16 >> col)) : j >= 6) {
            continue;
        }
        int i = index++;
        int slot = i % 6;
        Vec3 wall = Offset(stone, (slot % 3 - 1) * 11, 18 - 12 * (slot / 3), 0);
        float peel = Smooth(2.4f, 3.9f, t - slot * 0.21f) * (1 - back);
        float a = TAU * slot / 6 + 1.4f * t;
        Vec3 circle = Offset(v->player, 27 * cosf(a), 23 + 4 * sinf(3 * a), 25 * sinf(a));
        Vec3 letter = Offset(stone, 10.4f * (col - 2), 22 + 8 * (4 - row), 38 - 6 * (4 - row));
        Vec3 pos = Mix(wall, Mix(circle, letter, gather), i < 6 ? peel : gather * (1 - back));
        float blink = v->speed < 1 && fmodf(e->age + slot * 0.55f, 2.8f) < 0.14f ? 0.07f : 0.78f;
        float opacity = i < 6 ? blink + (1 - blink) * peel : gather * (1 - back);
        int form = ((i % 6) * 7 + 4) % 26;
        float size = (0.50f + 0.33f * peel) * (1 - gather) + gather * 0.53f;
        WildlifePortrait glyph = {
            .appearance = { .species = SPECIES_UNOWN, .form = form },
            .pose = FRONT,
            .centered = TRUE,
            .size = size,
            .opacity = opacity,
            .tilt = 0.23f * sinf(a) * peel * (1 - gather),
        };
        if (peel > 0) {
            Wildlife_Puff(Offset(pos, 0, 0, -2), 11 - 3 * gather, 0.55f * opacity * peel, GX_RGB(20, 22, 31));
        }
        Wildlife_Portrait(glyph, pos, gather > 0.95f && !back ? "initial" : peel > 0 ? "orbit"
                : v->speed > 8                                                       ? "freeze"
                                                                                     : "inscription");
    }
    if (back >= 1) {
        Leave(v, e, 26);
    }
}

static void Cloud(const WildlifeFrame *v)
{
    Encounter *e = &sScenes.sky;
    if (!e->active) {
        if (sScenes.nextCloud == 0) {
            sScenes.nextCloud = v->time + (v->debug ? 1 : 7 + Random(v->seed, 6) * 26);
        }
        if (v->time < sScenes.nextCloud) {
            return;
        }
        *e = (Encounter) { .home = v->player, .active = TRUE, .key = v->seed };
    }
    e->age += v->delta;
    float t = e->age;
    if (t > 19) {
        e->active = FALSE;
        sScenes.nextCloud = v->time + 54;
        return;
    }
    Vec3 cloud = Offset(e->home, -182 + 180 * Smooth(0, 6.4f, t) + 225 * Smooth(12.7f, 19, t), 73 + 3 * sinf(1.7f * t), -2);
    float open = Smooth(3.1f, 6.2f, t);
    float opacity = Smooth(0, 1.7f, t) * (1 - Smooth(16, 19, t));
    float ground;
    if (SIM_Config_prj_GetConfig()->castShadows && GroundHeight(v->field, cloud.x, cloud.z, v->player.y, &ground)) {
        Vec3 shade = { cloud.x, ground + 0.8f, cloud.z };
        if (Wildlife_Visible(shade)) {
            BeginLayer(0.28f * opacity, GX_RGB(5, 6, 11));
            WorldQuad(&v->view->origin, shade, (Vec3) { 47, 0, 0 }, (Vec3) { 0, 0, 24 });
            G3_End();
        }
    }
    for (int i = 0; i < 13; i++) {
        float a = i * 2.4f;
        float fade = 1 - Smooth(11, 15, t);
        Vec3 tuft = Offset(cloud, sinf(a) * (21 + 17 * open), 7 + cosf(a * 2) * 8, 13 + 4 * sinf(a * 3));
        Wildlife_Puff(tuft, 19 + 6 * sinf(a), (0.93f - 0.82f * open) * opacity * fade, GX_RGB(29, 30, 31));
    }
    if (open <= 0) {
        return;
    }
    Wildlife_Confidence(&e->group, SPECIES_SWABLU, e->key, 4, Range(e->home, v->player), v->speed > 8);
    Vec3 partner = v->player;
    Partner(v, &partner);
    int scout = 0;
    for (int i = 1; i < 4; i++) {
        if (e->group.member[i].personality > e->group.member[scout].personality) {
            scout = i;
        }
    }
    float invite = Smooth(5, 7.5f, t) * (1 - Smooth(10.5f, 13.1f, t)) * Smooth(0.3f, 0.8f, e->group.member[scout].confidence);
    e->blend += (invite - e->blend) * fminf(1, v->delta * 5);
    for (int i = 0; i < 5; i++) {
        BOOL leader = i == 4;
        float a = i * TAU / 4 + 0.95f * t;
        Vec3 p = leader ? cloud : Offset(cloud, open * 44 * cosf(a), 2 + sinf(6 * t + i) * 3, 26 * open * sinf(a));
        BOOL visit = i == scout && e->blend > 0.06f;
        if (visit) {
            p = Mix(p, Offset(partner, (partner.x <= v->player.x ? -23 : 23) + 3 * cosf(t * 3), 10 + 3 * sinf(6 * t), 2), e->blend);
        }
        int flap = (int)(t * (leader ? 5 : 10) + i) & 1;
        WildlifePortrait bird = {
            .appearance.species = leader ? SPECIES_ALTARIA : SPECIES_SWABLU,
            .size = leader ? 1.14f : 0.86f,
            .pose = (leader && t > 5.5f && t < 13 ? FRONT : SIDE) + flap,
            .right = leader || (visit ? partner.x <= v->player.x : t > 13 || sinf(a) < 0),
            .opacity = opacity * open,
            .tilt = leader ? 0.03f * cosf(t) : 0.14f * cosf(a),
        };
        Wildlife_Portrait(bird, p, visit ? "visit" : t > 12.7f ? "depart"
                : leader                                       ? "glide"
                                                               : "flock");
    }
}

void WildlifeEncounters_Draw(const WildlifeFrame *v)
{
    int map = v->map;
    if (map == MAP_HEADER_SOLACEON_RUINS_ROOM_1 || map == MAP_HEADER_SOLACEON_RUINS_ROOM_7) {
        if (Chance(v, SPECIES_UNOWN, 1)) {
            Inscriptions(v);
        }
        return;
    }
    if (v->cave || FieldWildlife_Interior(map)) {
        return;
    }
    BOOL lake = map == MAP_HEADER_LAKE_VERITY || map == MAP_HEADER_LAKE_VALOR || map == MAP_HEADER_LAKE_ACUITY;
    BOOL mountain = map == MAP_HEADER_ROUTE_211_WEST || map == MAP_HEADER_ROUTE_211_EAST || map == MAP_HEADER_ROUTE_208 || map == MAP_HEADER_ROUTE_207;
    if ((map == MAP_HEADER_TROPHY_GARDEN || map == MAP_HEADER_ROUTE_212_NORTH || map == MAP_HEADER_ROUTE_212_SOUTH) && Chance(v, SPECIES_DITTO, 0.46f)) {
        Impostor(v);
    }
    if ((lake || map == MAP_HEADER_CANALAVE_CITY || map == MAP_HEADER_ROUTE_205_NORTH) && v->night && Chance(v, SPECIES_MISDREAVUS, 0.62f)) {
        Reflection(v);
    }
    if ((map == MAP_HEADER_SNOWPOINT_CITY || map == MAP_HEADER_ACUITY_LAKEFRONT || map == MAP_HEADER_ROUTE_217) && Chance(v, SPECIES_SPHEAL, 0.6f)) {
        Snowballs(v);
    }
    if ((map == MAP_HEADER_ROUTE_229 || map == MAP_HEADER_ROUTE_225 || map == MAP_HEADER_ROUTE_212_SOUTH || map == MAP_HEADER_ROUTE_212_NORTH) && Chance(v, SPECIES_KECLEON, 0.55f)) {
        Camouflage(v);
    }
    if (!v->night && (lake || map == MAP_HEADER_ROUTE_205_NORTH || map == MAP_HEADER_ROUTE_205_SOUTH || map == MAP_HEADER_ROUTE_209) && Chance(v, SPECIES_BUIZEL, 0.52f)) {
        Skipping(v);
    }
    if (map == MAP_HEADER_ROUTE_228 && v->weather == OVERWORLD_WEATHER_SANDSTORM && Chance(v, SPECIES_CACNEA, 0.84f)) {
        Shelter(v);
    }
    if (v->calm && !v->night && (mountain || lake || map == MAP_HEADER_ROUTE_201 || map == MAP_HEADER_ROUTE_214 || map == MAP_HEADER_ROUTE_221) && Chance(v, SPECIES_ALTARIA, 0.44f)) {
        Cloud(v);
    }
}
