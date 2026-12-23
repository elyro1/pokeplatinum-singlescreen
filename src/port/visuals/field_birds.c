#include "port/visuals/field_birds.h"

#include <stdlib.h>
#include <string.h>

#include "constants/field/map_tile_behaviors.h"
#include "constants/species.h"

#include "port/gameplay/port_options.h"
#include "port/gameplay/world_seed.h"
#include "port/visuals/field_shore.h"

#include "field_world_particles.h"
#include "map_header.h"
#include "map_object.h"
#include "overworld_pokemon_assets.h"
#include "rtc.h"

// The walking sprites of the BW2 ROM: two frames each from behind, in front and the left side.
// Flying species spread and lower their wings in them. A texel is one world unit.
#define SPRITE_SIZE    32
#define SPRITE_FRAMES  6
#define SPRITE_COLORS  16
#define FRAME_BYTES    (SPRITE_SIZE * SPRITE_SIZE / 2)
#define TEXTURE_FRAMES 8
#define TEXTURE_LIMIT  0x4800
#define FRAME_BACK     0
#define FRAME_FRONT    2
#define FRAME_SIDE     4
#define RUN_LIMIT      (SPRITE_SIZE * SPRITE_SIZE / 2)
#define ART_LIMIT      4

// The shadow's edge is soft: three layers, each a little wider than the last.
#define SHADOW_LAYERS    3
#define SHADOW_MARGIN    2
#define SHADOW_SIZE      (SPRITE_SIZE + 2 * SHADOW_MARGIN)
#define SHADOW_RUN_LIMIT (SHADOW_SIZE * 4)

// Seconds between chances for a flock, and how often one comes.
#define PASS_PERIOD      45
#define PASS_PERCENT     75
#define PASS_BIRDS       8
#define PASS_HEIGHT      92
#define PASS_MARGIN      24
#define ROW_BACK         31
#define ROW_ASIDE        29
#define DEBUG_PERIOD     14
#define VERTEX_REACH     480 // World units from the player that G3's vertices can span.

#define GROUND_CELL_TILES 20
#define GROUND_FLOCKS     12
#define GROUND_BIRDS      5
#define GROUND_TRIES      10
#define GROUND_FAR_TILES  48
#define RISE_SECONDS      5
#define WING_SIZE         8

typedef struct {
    u8 x, y, length, color;
} Run;

typedef struct {
    int count;
    Run runs[RUN_LIMIT];
} SpriteFrame;

typedef struct {
    int count;
    Run runs[SHADOW_RUN_LIMIT];
} ShadowLayer;

typedef struct {
    u16 species;
    u32 lastUse;
    float colors[SPRITE_COLORS][3];
    SpriteFrame frames[SPRITE_FRAMES];
    ShadowLayer shadows[2][SHADOW_LAYERS]; // Wings up and down, from above.
    float middleX, middleY; // Of the body from the side.
    float feet; // Rows from the top to below the feet.
    u8 wing[3]; // Outline, dark and light color of the drawn wings.
} BirdArt;

enum FlightStyle {
    FLIGHT_FLAP, // Flaps and glides by turns.
    FLIGHT_FLUTTER, // Bats never stop and weave about.
    FLIGHT_DRIFT, // Balloons.
};

typedef struct {
    u16 species, leader; // The leader is SPECIES_NONE for more of the same.
    u8 regions; // Bits of enum FieldAtmosphereRegion.
    u8 hours; // HOURS_*
    u8 weight, least, most, style;
    float speed, beat; // World units a second, wing beats a second.
} FlockKind;

#define HOURS_DAY   1
#define HOURS_DUSK  2 // And dawn.
#define HOURS_NIGHT 4
#define PLAIN       (1 << FIELD_ATMOSPHERE_PLAIN)
#define FOREST      (1 << FIELD_ATMOSPHERE_FOREST)
#define SNOW        (1 << FIELD_ATMOSPHERE_SNOW)
#define COAST       (1 << FIELD_ATMOSPHERE_COAST)

static const FlockKind sKinds[] = {
    { SPECIES_STARAVIA, SPECIES_STARAPTOR, PLAIN | FOREST, HOURS_DAY | HOURS_DUSK, 5, 3, 7, FLIGHT_FLAP, 150, 4.2f },
    { SPECIES_STARAVIA, SPECIES_NONE, COAST, HOURS_DAY | HOURS_DUSK, 1, 3, 5, FLIGHT_FLAP, 150, 4.2f },
    { SPECIES_STARAPTOR, SPECIES_NONE, PLAIN | FOREST | SNOW, HOURS_DAY, 1, 1, 1, FLIGHT_FLAP, 130, 2.6f },
    { SPECIES_SWABLU, SPECIES_ALTARIA, PLAIN | SNOW, HOURS_DAY, 1, 3, 6, FLIGHT_FLAP, 105, 3.4f },
    { SPECIES_WINGULL, SPECIES_PELIPPER, COAST, HOURS_DAY | HOURS_DUSK, 5, 3, 6, FLIGHT_FLAP, 125, 2.8f },
    { SPECIES_DRIFBLIM, SPECIES_NONE, PLAIN | COAST, HOURS_DUSK, 1, 2, 4, FLIGHT_DRIFT, 48, 0.6f },
    { SPECIES_ZUBAT, SPECIES_GOLBAT, PLAIN | FOREST, HOURS_DUSK | HOURS_NIGHT, 3, 4, 8, FLIGHT_FLUTTER, 125, 6.5f },
    { SPECIES_NOCTOWL, SPECIES_NONE, PLAIN | FOREST | SNOW, HOURS_NIGHT, 3, 1, 2, FLIGHT_FLAP, 110, 2.2f },
};

typedef struct {
    const FlockKind *kind;
    u32 seed;
    int count;
    BOOL led;
    float start, reach, height;
    float headingX, headingZ;
    Vec3 middle; // Where its path is closest to the player, on the ground.
} Pass;

typedef struct {
    u32 key; // 0: unused.
    u16 species;
    u8 count;
    BOOL empty; // No room for them here.
    float x, y, z;
    float alarm; // The clock when they took off; negative while they are down.
    float headingX;
} GroundFlock;

static struct {
    float time, clock; // The clock keeps running across battles and menus.
    float arrival;
    int slot, map;
    BOOL flying;
    Pass pass;
    GroundFlock flocks[GROUND_FLOCKS];
    float playerX, playerZ, playerSpeed;
    BirdArt *art[ART_LIMIT];
    u32 uses;
} sBirds = { .slot = -1 };

typedef struct {
    FieldSystem *field;
    const FieldBirdsScene *scene;
    Vec3 origin, right, up, toward, light;
    float sunLength;
    int drawn;
} View;

static int DebugSpecies(void)
{
    static int species = -1;
    if (species < 0) {
        const char *value = getenv("PLATINUM_DEBUG_BIRDS");
        species = value ? atoi(value) : 0;
    }
    return species;
}

static int Texel(const u8 *frame, int x, int y)
{
    if (x < 0 || y < 0 || x >= SPRITE_SIZE || y >= SPRITE_SIZE) {
        return 0;
    }
    return frame[(y * SPRITE_SIZE + x) / 2] >> (x & 1) * 4 & 15;
}

static void LoadFrame(const u8 *texels, SpriteFrame *frame)
{
    frame->count = 0;
    for (int y = 0; y < SPRITE_SIZE; y++) {
        for (int x = 0; x < SPRITE_SIZE;) {
            int color = Texel(texels, x, y), start = x;
            while (x < SPRITE_SIZE && Texel(texels, x, y) == color) {
                x++;
            }
            if (color != 0 && frame->count < RUN_LIMIT) {
                frame->runs[frame->count++] = (Run) { start, y, x - start, color };
            }
        }
    }
}

// Layer by layer the outline moves out over the blurred edge.
static void LoadShadow(const u8 *texels, ShadowLayer layers[SHADOW_LAYERS])
{
    static const float thresholds[SHADOW_LAYERS] = { 0.72f, 0.42f, 0.16f };
    for (int layer = 0; layer < SHADOW_LAYERS; layer++) {
        ShadowLayer *shadow = &layers[layer];
        shadow->count = 0;
        for (int y = 0; y < SHADOW_SIZE; y++) {
            int start = -1;
            for (int x = 0; x <= SHADOW_SIZE; x++) {
                int covered = 0;
                for (int i = 0; i < 25 && x < SHADOW_SIZE; i++) {
                    covered += Texel(texels, x - SHADOW_MARGIN + i % 5 - 2, y - SHADOW_MARGIN + i / 5 - 2) != 0;
                }
                BOOL inside = covered > thresholds[layer] * 25;
                if (inside && start < 0) {
                    start = x;
                } else if (!inside && start >= 0) {
                    if (shadow->count < SHADOW_RUN_LIMIT) {
                        shadow->runs[shadow->count++] = (Run) { start, y, x - start, 0 };
                    }
                    start = -1;
                }
            }
        }
    }
}

// The outline is the darkest color; the wings take the two most common others.
static void ChooseWingColors(BirdArt *art)
{
    int texels[SPRITE_COLORS] = { 0 };
    const SpriteFrame *side = &art->frames[FRAME_SIDE];
    for (int i = 0; i < side->count; i++) {
        texels[side->runs[i].color] += side->runs[i].length;
    }
    float darkest = 100;
    for (int i = 1; i < SPRITE_COLORS; i++) {
        float tone = art->colors[i][0] + 2 * art->colors[i][1] + art->colors[i][2];
        if (texels[i] > 0 && tone < darkest) {
            darkest = tone;
            art->wing[0] = i;
        }
    }
    texels[art->wing[0]] = 0;
    for (int n = 1; n < 3; n++) {
        art->wing[n] = art->wing[0];
        for (int i = 1, most = 0; i < SPRITE_COLORS; i++) {
            if (texels[i] > most) {
                most = texels[i];
                art->wing[n] = i;
            }
        }
        texels[art->wing[n]] = 0;
    }
    float first = art->colors[art->wing[1]][1], second = art->colors[art->wing[2]][1];
    if (first > second) {
        u8 light = art->wing[1];
        art->wing[1] = art->wing[2];
        art->wing[2] = light;
    }
}

static const BirdArt *GetArt(int species)
{
    int slot = 0;
    for (int i = 0; i < ART_LIMIT; i++) {
        BirdArt *art = sBirds.art[i];
        if (art != NULL && art->species == species) {
            art->lastUse = ++sBirds.uses;
            return art;
        }
        if (art == NULL || (sBirds.art[slot] != NULL && art->lastUse < sBirds.art[slot]->lastUse)) {
            slot = i;
        }
    }
    static u8 texture[TEXTURE_LIMIT];
    OverworldPokemonAppearance appearance = { .species = species };
    u16 graphics = OverworldPokemonAssets_Resolve(&appearance);
    if (graphics == OVERWORLD_POKEMON_INVALID_GFX || OverworldPokemonAssets_IsLarge(graphics)) {
        return NULL;
    }
    u32 resource = OVERWORLD_POKEMON_RESOURCE_BASE + (graphics - OVERWORLD_POKEMON_GFX_BASE) / 2;
    u32 size = OverworldPokemonAssets_GetResourceSize(resource);
    // Frames, then the normal and the shiny palette, end the file.
    u32 tail = TEXTURE_FRAMES * FRAME_BYTES + 2 * SPRITE_COLORS * 2;
    if (size > sizeof(texture) || size < tail || !OverworldPokemonAssets_ReadResource(resource, texture)) {
        return NULL;
    }
    if (sBirds.art[slot] == NULL) {
        sBirds.art[slot] = malloc(sizeof(BirdArt));
        if (sBirds.art[slot] == NULL) {
            return NULL;
        }
    }
    BirdArt *art = sBirds.art[slot];
    memset(art, 0, sizeof(*art));
    art->species = species;
    art->lastUse = ++sBirds.uses;
    const u8 *frames = texture + size - tail, *palette = frames + TEXTURE_FRAMES * FRAME_BYTES;
    for (int i = 0; i < SPRITE_COLORS; i++) {
        int color = palette[i * 2] | palette[i * 2 + 1] << 8;
        for (int c = 0; c < 3; c++) {
            art->colors[i][c] = color >> 5 * c & 31;
        }
    }
    for (int i = 0; i < SPRITE_FRAMES; i++) {
        LoadFrame(frames + i * FRAME_BYTES, &art->frames[i]);
    }
    for (int i = 0; i < 2; i++) {
        LoadShadow(frames + (FRAME_BACK + i) * FRAME_BYTES, art->shadows[i]);
    }
    int left = SPRITE_SIZE, right = 0, top = SPRITE_SIZE, bottom = 0;
    const SpriteFrame *side = &art->frames[FRAME_SIDE];
    for (int i = 0; i < side->count; i++) {
        const Run *run = &side->runs[i];
        left = run->x < left ? run->x : left;
        right = run->x + run->length > right ? run->x + run->length : right;
        top = run->y < top ? run->y : top;
        bottom = run->y + 1 > bottom ? run->y + 1 : bottom;
    }
    art->middleX = (left + right) / 2.0f;
    art->middleY = (top + bottom) / 2.0f;
    art->feet = bottom;
    ChooseWingColors(art);
    return art;
}

static BOOL InReach(const View *view, Vec3 p)
{
    return fabsf(p.x - view->origin.x) < VERTEX_REACH && fabsf(p.y - view->origin.y) < VERTEX_REACH
        && fabsf(p.z - view->origin.z) < VERTEX_REACH;
}

static GXRgb Lit(const View *view, const float *color)
{
    return GX_RGB((int)(color[0] * view->light.x + 0.5f), (int)(color[1] * view->light.y + 0.5f), (int)(color[2] * view->light.z + 0.5f));
}

static void BeginSprite(void)
{
    SIM_SetFieldEffect(0, 0);
    G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, 44, 31, GX_POLYGON_ATTR_MISC_FOG);
    G3_Begin(GX_BEGIN_QUADS);
}

// A row of texels facing the camera; x and y count from p, to the right and up. Front moves it towards the camera.
static void FacingRun(const View *view, Vec3 p, float x, float y, float length, float front)
{
    Vec3 r = view->right, u = view->up, t = view->toward;
    Vec3 center = {
        p.x + r.x * (x + length / 2) + u.x * (y + 0.5f) + t.x * front,
        p.y + r.y * (x + length / 2) + u.y * (y + 0.5f) + t.y * front,
        p.z + r.z * (x + length / 2) + u.z * (y + 0.5f) + t.z * front,
    };
    WorldQuad(&view->origin, center, (Vec3) { r.x * length / 2, r.y * length / 2, r.z * length / 2 },
        (Vec3) { u.x / 2, u.y / 2, u.z / 2 });
}

// The texel (pivotX, pivotY) of the sprite comes to p.
static void DrawSprite(const View *view, const BirdArt *art, int frame, BOOL mirrored, Vec3 p, float pivotX, float pivotY)
{
    const SpriteFrame *sprite = &art->frames[frame];
    for (int i = 0; i < sprite->count; i++) {
        const Run *run = &sprite->runs[i];
        float x = mirrored ? pivotX - run->x - run->length : run->x - pivotX;
        G3_Color(Lit(view, art->colors[run->color]));
        FacingRun(view, p, x, pivotY - run->y - 1, run->length, 0);
    }
}

// Turned to the heading, the view from behind serves as the one from above.
static void DrawFlightShadow(View *view, const BirdArt *art, int wings, Vec3 bird, float base, float headingX, float headingZ, int id)
{
    float opacity = view->scene->shadow;
    float drop = (bird.y - base) * view->sunLength;
    Vec3 p = { bird.x + drop, 0, bird.z + drop };
    if (opacity < 0.02f || !GroundHeight(view->field, p.x, p.z, base, &p.y) || !InReach(view, p)) {
        return;
    }
    // The sea's surface lies above the height that things on it stand at.
    if (FieldShore_IsCoast(view->field->location->mapHeaderID)) {
        p.y = fmaxf(p.y, FIELD_SEA_LEVEL);
    }
    p.y += 0.7f;
    // Together the layers reach the full opacity.
    float layer = 1 - powf(1 - opacity, 1.0f / SHADOW_LAYERS);
    SIM_SetFieldEffect(23, layer);
    for (int i = 0; i < SHADOW_LAYERS; i++) {
        const ShadowLayer *shadow = &art->shadows[wings][i];
        // Birds share the layers' IDs, so that crossing shadows don't add up.
        G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, id + i, 31, GX_POLYGON_ATTR_MISC_FOG);
        G3_Begin(GX_BEGIN_QUADS);
        for (int j = 0; j < shadow->count; j++) {
            const Run *run = &shadow->runs[j];
            float across = run->x + run->length / 2.0f - SHADOW_SIZE / 2.0f, along = SHADOW_SIZE / 2.0f - run->y - 0.5f;
            Vec3 center = { p.x - headingZ * across + headingX * along, p.y, p.z + headingX * across + headingZ * along };
            WorldQuad(&view->origin, center, (Vec3) { -headingZ * run->length / 2, 0, headingX * run->length / 2 },
                (Vec3) { headingX / 2, 0, headingZ / 2 });
        }
        G3_End();
    }
}

static int Hours(void)
{
    float hour = FieldVisuals_GetTime(GetSecondsSinceMidnight()) / 3600.0f;
    if (hour < 5 || hour >= 20) {
        return HOURS_NIGHT;
    }
    return hour < 7 || hour >= 17.5f ? HOURS_DUSK : HOURS_DAY;
}

static const FlockKind *ChooseKind(int region, float roll)
{
    int total = 0, hours = Hours();
    for (int pass = 0; pass < 2; pass++) {
        int left = (int)(roll * total);
        for (int i = 0; i < NELEMS(sKinds); i++) {
            const FlockKind *kind = &sKinds[i];
            if (DebugSpecies() > SPECIES_NONE) {
                if (kind->species == DebugSpecies()) {
                    return kind;
                }
                continue;
            }
            if (!(kind->regions & 1 << region) || !(kind->hours & hours)) {
                continue;
            }
            if (pass == 0) {
                total += kind->weight;
            } else if ((left -= kind->weight) < 0) {
                return kind;
            }
        }
    }
    return NULL;
}

// Each period has one chance for a flock. It crosses the view near the player, mostly sideways.
static void SchedulePass(View *view)
{
    int period = DebugSpecies() > 0 ? DEBUG_PERIOD : PASS_PERIOD;
    int slot = (int)(sBirds.clock / period);
    if (sBirds.flying || slot == sBirds.slot || !view->scene->calm) {
        return;
    }
    u32 seed = (u32)slot * 0x3c6ef372u ^ (u32)view->field->location->mapHeaderID * 0x1b873593u;
    float wait = DebugSpecies() > 0 ? 1 : Random(seed, 1) * (period - 15);
    if (sBirds.clock - slot * period < wait) {
        return;
    }
    sBirds.slot = slot;
    if (DebugSpecies() == 0 && Random(seed, 2) * 100 >= PASS_PERCENT) {
        return;
    }
    const FlockKind *kind = ChooseKind(view->scene->region, Random(seed, 3));
    if (kind == NULL) {
        return;
    }
    Pass *pass = &sBirds.pass;
    float angle = (Random(seed, 5) - 0.5f) * 1.5f + (Random(seed, 4) < 0.5f ? TAU / 2 : 0);
    *pass = (Pass) {
        .kind = kind,
        .seed = seed,
        .count = kind->least + (int)(Random(seed, 6) * (kind->most - kind->least + 1)),
        .led = kind->leader != SPECIES_NONE && Random(seed, 7) < 0.5f,
        .start = sBirds.clock,
        .height = PASS_HEIGHT + 24 * Random(seed, 8),
        .headingX = cosf(angle),
        .headingZ = sinf(angle),
    };
    pass->middle = (Vec3) {
        view->origin.x + (Random(seed, 9) - 0.5f) * 96, view->origin.y, view->origin.z + 44 + (Random(seed, 10) - 0.5f) * 112
    };
    // Half the view and some more, so that they come and go out of sight.
    pass->reach = (ViewSideTiles(view->field) * 16 + PASS_MARGIN) / fabsf(pass->headingX);
    sBirds.flying = TRUE;
}

static int FlightFrame(float headingX, float headingZ, BOOL *mirrored)
{
    *mirrored = FALSE;
    if (fabsf(headingX) < 0.6f * fabsf(headingZ)) {
        return headingZ < 0 ? FRAME_BACK : FRAME_FRONT;
    }
    *mirrored = headingX > 0;
    return FRAME_SIDE;
}

static void DrawPass(View *view)
{
    const Pass *pass = &sBirds.pass;
    const FlockKind *kind = pass->kind;
    float age = sBirds.clock - pass->start, along = kind->speed * age - pass->reach;
    BOOL visible = FALSE;
    for (int i = 0; i < pass->count && i < PASS_BIRDS; i++) {
        const BirdArt *art = GetArt(i == 0 && pass->led ? kind->leader : kind->species);
        if (art == NULL) {
            break;
        }
        // A loose V behind the first.
        int rank = (i + 1) / 2, side = i & 1 ? 1 : -1;
        float a = TAU * Random(pass->seed, 20 + i), b = TAU * Random(pass->seed, 40 + i);
        float back = rank * ROW_BACK + 10 * Random(pass->seed, 60 + i) + 4 * sinf(0.7f * age + a);
        float aside = side * rank * ROW_ASIDE + 9 * (Random(pass->seed, 80 + i) - 0.5f) + 4 * sinf(0.9f * age + b);
        float height = pass->height + 4 * sinf(1.1f * age + a) + 6 * (Random(pass->seed, 100 + i) - 0.5f);
        // Beats come in bursts, with a glide on spread wings in between.
        float beats = kind->beat * (age + 0.35f * Random(pass->seed, 120 + i)) + 0.3f * i;
        int wings = (int)(beats * 2) & 1;
        if (kind->style == FLIGHT_FLAP) {
            float cycle = fmodf(age + 0.16f * rank + 0.5f * Random(pass->seed, 140 + i), 3.4f);
            if (cycle > 2) {
                wings = 0;
                height -= 5 * sinf((cycle - 2) / 1.4f * TAU / 2);
            } else {
                height += wings ? 1.2f : 0;
            }
        } else if (kind->style == FLIGHT_FLUTTER) {
            aside += 15 * sinf(2.3f * age + b) + 6 * sinf(5.1f * age + a);
            back += 9 * sinf(1.7f * age + a);
            height += 8 * sinf(3.1f * age + b);
        } else {
            height += 8 * sinf(0.8f * age + b);
            aside *= 1.3f;
        }
        Vec3 p = {
            pass->middle.x + pass->headingX * (along - back) - pass->headingZ * aside,
            pass->middle.y + height,
            pass->middle.z + pass->headingZ * (along - back) + pass->headingX * aside,
        };
        if (!InReach(view, p)) {
            continue;
        }
        DrawFlightShadow(view, art, wings, p, pass->middle.y, pass->headingX, pass->headingZ, 34);
        if (!PointVisible(view->field, p)) {
            continue;
        }
        visible = TRUE;
        BOOL mirrored;
        int frame = FlightFrame(pass->headingX, pass->headingZ, &mirrored) + wings;
        BeginSprite();
        DrawSprite(view, art, frame, mirrored, p, SPRITE_SIZE / 2.0f, SPRITE_SIZE / 2.0f);
        G3_End();
        view->drawn++;
    }
    // Someone on a Bicycle may keep up with them.
    if (along > pass->reach + ROW_BACK * PASS_BIRDS / 2 && !visible) {
        sBirds.flying = FALSE;
    }
}

static BOOL ObjectNear(FieldSystem *field, float x, float z, float distance)
{
    int index = 0;
    MapObject *object, *player = PlayerAvatar_GetMapObject(field->playerAvatar);
    while (MapObjectMan_FindObjectWithStatus(field->mapObjMan, &object, &index, MAP_OBJ_STATUS_0)) {
        VecFx32 p;
        MapObject_GetPosPtr(object, &p);
        float dx = p.x / (float)FX32_ONE - x, dz = p.z / (float)FX32_ONE - z;
        if (object != player && dx * dx + dz * dz < distance * distance) {
            return TRUE;
        }
    }
    return FALSE;
}

// Open, level ground with nothing on it.
static BOOL GroundIsOpen(FieldSystem *field, int x, int z, float hint, float *height)
{
    for (int i = 0; i < 9; i++) {
        int tileX = x + i % 3 - 1, tileZ = z + i / 3 - 1;
        float level;
        if (TileBehavior(field, tileX, tileZ) != TILE_BEHAVIOR_NONE || TerrainCollisionManager_CheckCollision(field, tileX, tileZ)
            || !GroundHeight(field, (tileX + 0.5f) * 16, (tileZ + 0.5f) * 16, hint, &level)) {
            return FALSE;
        }
        if (i > 0 && fabsf(level - *height) > 0.5f) {
            return FALSE;
        }
        *height = level;
    }
    // Beyond the reach of the player, the sea has the behavior of plain ground.
    return !FieldShore_IsCoast(field->location->mapHeaderID) || *height > FIELD_SEA_LEVEL;
}

// FALSE to try again: the land may still be loading.
static BOOL SettleFlock(View *view, GroundFlock *flock, int cellX, int cellZ, BOOL arriving)
{
    FieldSystem *field = view->field;
    flock->alarm = -1;
    flock->empty = TRUE;
    int hours = Hours();
    float chance = MapHeader_IsTown(field->location->mapHeaderID) ? 0.75f : 0.45f;
    if (Random(flock->key, 1) >= (hours == HOURS_NIGHT ? chance / 3 : chance)) {
        return TRUE;
    }
    // Murkrow gather in the evening.
    flock->species = hours == HOURS_DAY || (hours == HOURS_DUSK && Random(flock->key, 2) < 0.5f) ? SPECIES_STARLY : SPECIES_MURKROW;
    flock->count = (flock->species == SPECIES_STARLY ? 3 : 2) + (int)(Random(flock->key, 3) * (flock->species == SPECIES_STARLY ? 3 : 2));
    BOOL loaded = FALSE;
    for (int attempt = 0; attempt < GROUND_TRIES; attempt++) {
        int x = cellX * GROUND_CELL_TILES + (int)(Random(flock->key, 10 + attempt) * GROUND_CELL_TILES);
        int z = cellZ * GROUND_CELL_TILES + (int)(Random(flock->key, 30 + attempt) * GROUND_CELL_TILES);
        float height = 0;
        loaded |= TileBehavior(field, x, z) != 255;
        if (!GroundIsOpen(field, x, z, view->origin.y, &height)) {
            continue;
        }
        Vec3 p = { (x + 0.5f) * 16, height, (z + 0.5f) * 16 };
        float dx = p.x - view->origin.x, dz = p.z - view->origin.z;
        // They don't appear before the player's eyes, nor right next to anybody.
        if ((!arriving && PointVisible(field, p)) || dx * dx + dz * dz < 72 * 72 || ObjectNear(field, p.x, p.z, 40)) {
            continue;
        }
        flock->x = p.x;
        flock->y = p.y;
        flock->z = p.z;
        flock->empty = FALSE;
        return TRUE;
    }
    return loaded && !arriving;
}

static u32 CellKey(FieldSystem *field, int cellX, int cellZ)
{
    int map = field->location->mapHeaderID;
    u32 key = WorldSeed_Current(field->saveData) ^ (u32)cellX * 0x2f0b4c47u ^ (u32)cellZ * 0x6c8e9cf5u
        ^ (u32)(MapHeader_IsOnMainMatrix(map) ? 0 : map) * 0x27d4eb2fu ^ (u32)(GetSecondsSinceMidnight() / 7200) * 0x165667b1u;
    return key != 0 ? key : 1;
}

static void UpdateFlocks(View *view, BOOL arriving)
{
    FieldSystem *field = view->field;
    for (int i = 0; i < GROUND_FLOCKS; i++) {
        GroundFlock *flock = &sBirds.flocks[i];
        if (flock->key != 0 && !flock->empty
            && (fabsf(flock->x - view->origin.x) > GROUND_FAR_TILES * 16 || fabsf(flock->z - view->origin.z) > GROUND_FAR_TILES * 16)) {
            flock->key = 0;
        }
    }
    if (!view->scene->calm || view->scene->region == FIELD_ATMOSPHERE_SNOW) {
        return;
    }
    int playerX = (int)floorf(view->origin.x / 16), playerZ = (int)floorf(view->origin.z / 16), side = ViewSideTiles(field) + 6;
    int firstX = (int)floorf((float)(playerX - side) / GROUND_CELL_TILES), lastX = (int)floorf((float)(playerX + side) / GROUND_CELL_TILES);
    int firstZ = (int)floorf((float)(playerZ - 18) / GROUND_CELL_TILES), lastZ = (int)floorf((float)(playerZ + 14) / GROUND_CELL_TILES);
    for (int z = firstZ; z <= lastZ; z++) {
        for (int x = firstX; x <= lastX; x++) {
            u32 key = CellKey(field, x, z);
            GroundFlock *unused = NULL;
            BOOL known = FALSE;
            for (int i = 0; i < GROUND_FLOCKS && !known; i++) {
                GroundFlock *flock = &sBirds.flocks[i];
                known = flock->key == key;
                // Empty places are only remembered while there is room.
                if (flock->key == 0 || (flock->empty && unused == NULL)) {
                    unused = flock;
                }
            }
            if (!known && unused != NULL) {
                *unused = (GroundFlock) { .key = key };
                if (!SettleFlock(view, unused, x, z, arriving)) {
                    unused->key = 0;
                }
            }
        }
    }
}

// A runner startles them from afar. Somebody who stands still can watch them.
static BOOL IsStartled(const View *view, const GroundFlock *flock)
{
    float dx = flock->x - view->origin.x, dz = flock->z - view->origin.z;
    float distance = sBirds.playerSpeed > 80 ? 80 : (sBirds.playerSpeed > 8 ? 46 : 26);
    return dx * dx + dz * dz < distance * distance || !view->scene->calm || ObjectNear(view->field, flock->x, flock->z, 20);
}

// Where a bird stands after its hop number: near the others, never in the same spot.
static void HopSpot(const GroundFlock *flock, int bird, int hop, float *x, float *z)
{
    u32 seed = flock->key ^ (u32)(bird + 1) * 0x51ed270bu;
    float angle = TAU * (bird + 0.6f * Random(seed, 200 + hop)) / flock->count;
    float radius = 9 + 11 * Random(seed, 400 + hop);
    *x = flock->x + radius * cosf(angle);
    *z = flock->z + radius * sinf(angle);
}

// Small birds have no flying frames; they get wings of their own. One wing seen from the side of a
// bird that faces left, raised and lowered. O: outline, D: dark, L: light.
static const char sWings[2][WING_SIZE][WING_SIZE + 1] = {
    {
        "    OOO ",
        "   ODDDO",
        "  ODDDLO",
        "  ODDLO ",
        " ODDLO  ",
        " ODLO   ",
        " ODO    ",
        "  O     ",
    },
    {
        " OOOO   ",
        " ODDDO  ",
        " ODDDLO ",
        "  ODDLO ",
        "  ODDLO ",
        "   ODLO ",
        "    OLO ",
        "     O  ",
    },
};

static void DrawWing(const View *view, const BirdArt *art, Vec3 p, BOOL mirrored, BOOL lowered, float x, float front)
{
    // The shoulder is the lower left corner of the raised wing, the upper left one of the lowered.
    float top = lowered ? 1.5f : WING_SIZE + 0.5f;
    for (int row = 0; row < WING_SIZE; row++) {
        for (int column = 0; column < WING_SIZE; column++) {
            char texel = sWings[lowered][row][column];
            if (texel == ' ') {
                continue;
            }
            float left = x + column;
            G3_Color(Lit(view, art->colors[art->wing[texel == 'O' ? 0 : (texel == 'D' ? 1 : 2)]]));
            FacingRun(view, p, mirrored ? -left - 1 : left, top - row - 1, 1, front);
        }
    }
}

static void DrawFootShadow(View *view, Vec3 ground, float height, int id)
{
    float fade = 1 / (1 + height * 0.05f), radius = 5.5f + height * 0.03f;
    if (fade * 0.42f < 0.03f || !InReach(view, ground)) {
        return;
    }
    SIM_SetFieldEffect(1, 0.42f * fade);
    G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, id, 30, GX_POLYGON_ATTR_MISC_FOG);
    G3_Color(GX_RGB(3, 4, 5));
    G3_Begin(GX_BEGIN_QUADS);
    WorldQuad(&view->origin, (Vec3) { ground.x, ground.y + 0.5f, ground.z }, (Vec3) { radius, 0, 0 }, (Vec3) { 0, 0, radius * 0.7f });
    G3_End();
}

static void DrawStandingBird(View *view, const BirdArt *art, const GroundFlock *flock, int bird)
{
    u32 seed = flock->key ^ (u32)(bird + 1) * 0x9e3779b9u;
    float pause = 1.6f + 2.2f * Random(seed, 1);
    float turns = sBirds.clock / pause + Random(seed, 2);
    int hop = (int)turns & 63;
    float phase = (turns - floorf(turns)) * pause; // Seconds since it set off.
    float fromX, fromZ, toX, toZ;
    // Many stay where they are and peck for a while.
    int stay = hop - hop % 3;
    HopSpot(flock, bird, hop % 3 == 0 ? (hop + 61) & 63 : stay, &fromX, &fromZ);
    HopSpot(flock, bird, stay, &toX, &toZ);
    float u = hop % 3 == 0 ? fminf(phase / 0.55f, 1) : 1;
    Vec3 p = { fromX + (toX - fromX) * u, flock->y, fromZ + (toZ - fromZ) * u };
    DrawFootShadow(view, p, 0, 38 + bird);
    if (!PointVisible(view->field, p)) {
        return;
    }
    BOOL hopping = u < 1;
    BOOL mirrored = hopping ? toX > fromX : Random(seed, 300 + stay) < 0.5f;
    float peck = 0;
    if (hopping) {
        p.y += 2.5f * fabsf(sinf(u * TAU));
        mirrored = toX > fromX;
    } else if (Random(seed, 500 + hop) < 0.7f) {
        // Two or three pecks at the ground.
        float t = phase - 0.7f;
        peck = t > 0 && t < 0.9f && fmodf(t, 0.3f) < 0.14f ? 1 : 0;
        mirrored = toX > fromX;
    }
    int frame = FRAME_SIDE;
    if (!hopping && Random(seed, 700 + stay) < 0.25f) {
        frame = FRAME_FRONT;
    }
    // The feet stay put while the body dips.
    const SpriteFrame *sprite = &art->frames[frame];
    BeginSprite();
    for (int i = 0; i < sprite->count; i++) {
        const Run *run = &sprite->runs[i];
        float x = mirrored && frame == FRAME_SIDE ? art->middleX - run->x - run->length : run->x - art->middleX;
        float y = art->feet - run->y - 1;
        if (peck > 0 && y > 3) {
            float lean = frame == FRAME_SIDE ? (mirrored ? 1 : -1) : 0;
            y -= 2;
            x += lean * (y > 6 ? 2 : 1);
        }
        G3_Color(Lit(view, art->colors[run->color]));
        FacingRun(view, p, x, y, run->length, 0);
    }
    G3_End();
    view->drawn++;
}

static BOOL DrawRisingBird(View *view, const BirdArt *art, const GroundFlock *flock, int bird)
{
    u32 seed = flock->key ^ (u32)(bird + 1) * 0x9e3779b9u;
    // One after the other, within a moment.
    float age = sBirds.clock - flock->alarm - 0.28f * Random(seed, 900);
    float startX, startZ;
    HopSpot(flock, bird, 0, &startX, &startZ);
    if (age < 0) {
        age = 0;
    }
    if (age > RISE_SECONDS) {
        return FALSE;
    }
    float speed = 125 + 30 * Random(seed, 901);
    float gone = speed * (age - 0.45f * (1 - expf(-age / 0.45f)));
    // They fan out, most of them away from the camera.
    float angle = ((bird + 0.8f * Random(seed, 902)) / flock->count - 0.7f) * 1.5f;
    float height = 74 * age / (1 + 0.16f * age) + 5 * Smooth(0, 0.12f, age) + 2 * sinf(9 * age + bird);
    Vec3 p = {
        startX + flock->headingX * cosf(angle) * gone, flock->y + height, startZ + sinf(angle) * gone + 3 * sinf(5 * age + bird)
    };
    float ground;
    if (GroundHeight(view->field, p.x, p.z, flock->y, &ground)) {
        DrawFootShadow(view, (Vec3) { p.x, ground, p.z }, height, 38 + bird);
    }
    // From the feet, where a standing bird is held, to the middle of the body.
    float rise = art->feet - art->middleY;
    p = (Vec3) { p.x + view->up.x * rise, p.y + view->up.y * rise, p.z + view->up.z * rise };
    if (!InReach(view, p) || !PointVisible(view->field, p)) {
        return age < 1;
    }
    BOOL mirrored = flock->headingX > 0;
    BOOL lowered = (int)(age * 17 + bird * 0.7f) & 1;
    BeginSprite();
    DrawWing(view, art, p, mirrored, lowered, -2.5f, -0.6f);
    DrawSprite(view, art, FRAME_SIDE, mirrored, p, art->middleX, art->middleY);
    DrawWing(view, art, p, mirrored, lowered, 0.5f, 0.6f);
    G3_End();
    view->drawn++;
    return TRUE;
}

static void DrawFlocks(View *view)
{
    for (int i = 0; i < GROUND_FLOCKS; i++) {
        GroundFlock *flock = &sBirds.flocks[i];
        if (flock->key == 0 || flock->empty) {
            continue;
        }
        const BirdArt *art = GetArt(flock->species);
        if (art == NULL) {
            return;
        }
        if (flock->alarm < 0 && IsStartled(view, flock)) {
            flock->alarm = sBirds.clock;
            flock->headingX = flock->x < view->origin.x ? -1 : 1;
        }
        BOOL flying = FALSE;
        for (int bird = 0; bird < flock->count; bird++) {
            if (flock->alarm < 0) {
                DrawStandingBird(view, art, flock, bird);
            } else {
                flying |= DrawRisingBird(view, art, flock, bird);
            }
        }
        // The place stays empty until the player has been away.
        if (flock->alarm >= 0 && !flying) {
            flock->count = 0;
        }
    }
}

int FieldBirds_GetFlocks(FieldBirdFlock *flocks, int capacity)
{
    int count = 0;
    if (sBirds.flying && count < capacity) {
        const Pass *pass = &sBirds.pass;
        flocks[count++] = (FieldBirdFlock) {
            pass->kind->species, pass->count, (int)floorf(pass->middle.x / 16), (int)floorf(pass->middle.z / 16), TRUE, FALSE
        };
    }
    for (int i = 0; i < GROUND_FLOCKS && count < capacity; i++) {
        const GroundFlock *flock = &sBirds.flocks[i];
        if (flock->key != 0 && !flock->empty && flock->count > 0) {
            flocks[count++] = (FieldBirdFlock) {
                flock->species, flock->count, (int)floorf(flock->x / 16), (int)floorf(flock->z / 16), FALSE, flock->alarm >= 0
            };
        }
    }
    return count;
}

int FieldBirds_Draw(FieldSystem *field, const FieldBirdsScene *scene)
{
    // The menu offers the one only with the other.
    if (!PortOptions_LivingWorld() || !SIM_Config_prj_GetConfig()->overworldEncounters) {
        sBirds.flying = FALSE;
        memset(sBirds.flocks, 0, sizeof(sBirds.flocks));
        return 0;
    }
    const VecFx32 *player = PlayerAvatar_GetPos(field->playerAvatar);
    int map = field->location->mapHeaderID;
    float x = player->x / (float)FX32_ONE, z = player->z / (float)FX32_ONE;
    float delta = scene->time - sBirds.time, step = hypotf(x - sBirds.playerX, z - sBirds.playerZ);
    if (delta < 0 || step > 160) {
        // Back from a battle or a menu, or somewhere new: nobody waited in the air.
        delta = 0;
        sBirds.flying = FALSE;
        for (int i = 0; i < GROUND_FLOCKS; i++) {
            if (sBirds.flocks[i].alarm >= 0) {
                sBirds.flocks[i].count = 0;
            }
        }
        if (step > 160 || sBirds.map != map) {
            sBirds.arrival = sBirds.clock;
            memset(sBirds.flocks, 0, sizeof(sBirds.flocks));
        }
        if (DebugSpecies() > 0) {
            sBirds.slot = (int)(sBirds.clock / DEBUG_PERIOD) - 1;
        }
    }
    sBirds.time = scene->time;
    sBirds.map = map;
    sBirds.clock += fminf(delta, 0.1f);
    sBirds.playerX = x;
    sBirds.playerZ = z;
    if (delta > 0) {
        // A step's speed is uneven from frame to frame.
        sBirds.playerSpeed += (step / delta - sBirds.playerSpeed) * fminf(delta * 8, 1);
    }

    const MtxFx43 *camera = NNS_G3dGlbGetCameraMtx();
    View view = {
        .field = field,
        .scene = scene,
        .origin = BeginWorldParticles(field),
        .right = { camera->_00 / (float)FX32_ONE, camera->_10 / (float)FX32_ONE, camera->_20 / (float)FX32_ONE },
        .up = { camera->_01 / (float)FX32_ONE, camera->_11 / (float)FX32_ONE, camera->_21 / (float)FX32_ONE },
        .toward = { camera->_02 / (float)FX32_ONE, camera->_12 / (float)FX32_ONE, camera->_22 / (float)FX32_ONE },
        .light = AreaLight(field),
        .sunLength = FieldVisuals_SunShadowLength(FieldVisuals_GetTime(GetSecondsSinceMidnight())),
    };
    UpdateFlocks(&view, sBirds.clock - sBirds.arrival < 0.5f);
    DrawFlocks(&view);
    SchedulePass(&view);
    if (sBirds.flying) {
        DrawPass(&view);
    }
    EndWorldParticles();
    return view.drawn;
}
