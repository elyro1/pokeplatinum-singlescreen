#include "port/visuals/local_scenes.h"

#include <stdlib.h>
#include <string.h>

#include "constants/overworld_weather.h"
#include "generated/map_headers.h"

#include "overlay005/object_event_gfx_data.h"
#include "port/assets/follower_assets.h"
#include "port/gameplay/moving_weather.h"
#include "port/gameplay/port_options.h"
#include "port/gameplay/run_config.h"
#include "port/visuals/rare_events.h"
#include "port/visuals/field_shore.h"

#include "billboard.h"
#include "field_overworld_weather.h"
#include "field_sprite.h"
#include "field_task.h"
#include "player_avatar.h"
#include "local_scene_schedule.h"
#include "map_object.h"
#include "narc.h"
#include "system_data.h"
#include "system_vars.h"

#include "res/graphics/field_sprites/field_sprites.naix"

typedef struct {
    int graphics, species;
    float colors[SPRITE_COLORS][3];
    SpriteFrame frames[4][4];
    int feet, side;
} LocalArt;

static LocalArt sArt[LOCAL_SCENE_CAPACITY];
static LocalScene sVisible;
static const FieldSystem *sOwner;
static int sMap;
static struct {
    const FieldSystem *owner;
    int event, day;
    float time, approached;
    BOOL first, trail;
} sVisit;

void LocalScenes_Reset(void)
{
    sOwner = NULL;
    sVisible.event = RARE_NONE;
    sVisible.count = 0;
}

const LocalScene *LocalScenes_GetSnapshot(const FieldSystem *field)
{
    return sOwner == field && sMap == field->location->mapHeaderID ? &sVisible : NULL;
}

// Only count actors actually drawn on the last field frame. Cutscenes and
// distant sightings should never complete a journal entry.
void LocalScenes_Observe(FieldSystem *field)
{
    const LocalScene *seen = LocalScenes_GetSnapshot(field);
    if (!seen || !seen->event || sVisit.approached >= 0 || !SIM_Config_prj_GetConfig()->rareWorldEvents
        || !field->playerAvatar || field->processManager->pause || FieldSystem_IsRunningTask(field)) {
        return;
    }
    if (RareEvents_InReach(seen, PlayerAvatar_GetXPos(field->playerAvatar), PlayerAvatar_GetZPos(field->playerAvatar), &sVisit.trail)) {
        sVisit.approached = sVisit.time;
        if (RunConfig_IsActive() && !RunConfig_IsReadOnly()) {
            u32 bit = RareEvents_Bit(seen->event);
            sVisit.first = !(RunConfig_Get()->discoveries & bit);
            RunConfig_Get()->discoveries |= bit;
        }
    }
}

static BOOL LoadPerson(LocalArt *art, NARC *narc, int graphics)
{
    // Use the same walk cycle and texture dictionary as ordinary townspeople.
    const ObjectEventGfxFileEntry *entry = gObjectEventGfxTexturesTable + OVERWORLD_POKEMON_VARIANTS * 2;
    while (entry->id != OBJ_EVENT_GFX_SENTINEL_ID && entry->id != graphics) {
        entry++;
    }
    static u32 texture[TEXTURE_LIMIT / sizeof(u32)];
    u32 walk[32];
    if (entry->id != graphics || !narc || NARC_GetMemberSize(narc, entry->narcIdx) > sizeof(texture)
        || NARC_GetMemberSize(narc, generic_walk_bin) > sizeof(walk)) {
        return FALSE;
    }
    NARC_ReadWholeMember(narc, entry->narcIdx, texture);
    NARC_ReadWholeMember(narc, generic_walk_bin, walk);
    BillboardGfxSequence sequence;
    BillboardGfxSequence_SetData(walk, &sequence);
    NNSG3dResTex *tex = NNS_G3dGetTex((NNSG3dResFileHeader *)texture);
    if (!tex) {
        return FALSE;
    }
    const u8 *palette = GetPlttDataVRAMBuffer(tex, 0);
    if (!palette) {
        return FALSE;
    }
    LoadColors(palette, art->colors);
    for (int dir = 0; dir < 4; dir++) {
        for (int step = 0; step < 4; step++) {
            BillboardTexPlttIndex index = BillboardGfxSequence_GetTexPlttIndexAt(&sequence, dir * 16 + step * 4);
            const u8 *frame = GetTextureDataVRAMBuffer(tex, index.textureIdx);
            if (!frame) {
                return FALSE;
            }
            LoadFrame(frame, SPRITE_SIZE, &art->frames[dir][step]);
        }
    }
    return TRUE;
}

static BOOL LoadArt(LocalArt *art, NARC *narc, const LocalSceneActor *a)
{
    if (art->graphics == a->graphics && art->species == a->species) {
        return TRUE;
    }
    art->graphics = art->species = 0;
    art->side = SPRITE_SIZE;
    if (a->species) {
        const u8 *frames = PokemonFrames(a->species, &art->side);
        if (!frames) {
            return FALSE;
        }
        int bytes = art->side * art->side / 2;
        LoadColors(frames + TEXTURE_FRAMES * bytes, art->colors);
        for (int i = 0; i < TEXTURE_FRAMES; i++) {
            LoadFrame(frames + i * bytes, art->side, &art->frames[i / 2][i % 2]);
        }
    } else if (!LoadPerson(art, narc, a->graphics)) {
        return FALSE;
    }
    art->species = a->species;
    art->graphics = a->graphics;
    const SpriteFrame *front = &art->frames[DIR_SOUTH][0];
    art->feet = front->count ? front->runs[front->count - 1].y + 1 : art->side;
    return TRUE;
}

// A dot is transparent. Each run of one colour takes a single quad.
static void DrawPropRows(const SpriteView *view, Vec3 p, const char *const *rows, int height)
{
    static const GXRgb colors[] = {
        0, GX_RGB(5, 5, 8), GX_RGB(14, 8, 5), GX_RGB(25, 13, 5), GX_RGB(31, 23, 5),
        GX_RGB(31, 29, 19), GX_RGB(16, 23, 30), GX_RGB(31, 31, 31), GX_RGB(4, 20, 17), GX_RGB(29, 5, 5)
    };
    float left = -(float)strlen(rows[0]) / 2;
    for (int y = 0; y < height; y++) {
        const char *row = rows[y];
        for (int x = 0; row[x];) {
            int start = x++;
            while (row[x] == row[start]) {
                x++;
            }
            if (row[start] != '.') {
                G3_Color(colors[row[start] - '0']);
                FacingRun(view, p, left + start, height - 1 - y, x - start, 1);
            }
        }
    }
}

static void DrawFirework(const SpriteView *view, Vec3 p, const LocalSceneActor *a, float t)
{
    static const GXRgb colors[] = { GX_RGB(31, 8, 13), GX_RGB(31, 23, 3), GX_RGB(6, 25, 31) };
    float age = RareEvents_FireworkAge(t, a->frame) - 0.75f;
    if (age < 0) {
        G3_Color(GX_RGB(31, 30, 18));
        FacingRun(view, p, -1, 0, 3, 1);
        for (int i = 1; i < 6; i++) {
            FacingRun(view, p, 0, -i, 1, 1);
        }
        return;
    }
    for (int i = 0; i < 16; i++) {
        float angle = i * TAU / 16;
        float speed = i % 2 ? 11 : 17;
        for (int j = 0; j < 4; j++) {
            float flight = fmaxf(0, age - 0.07f * j);
            float x = roundf(cosf(angle) * speed * flight);
            float y = roundf((sinf(angle) * speed - 10 * flight) * flight);
            G3_Color(j ? colors[a->frame] : GX_RGB(31, 31, 25));
            FacingRun(view, p, x - 1, y, j ? 2 : 3, 1);
            if (!j) {
                FacingRun(view, p, x, y + 1, 1, 1);
                FacingRun(view, p, x, y - 1, 1, 1);
            }
        }
    }
}

static void DrawEffect(const SpriteView *view, const LocalSceneActor *a, Vec3 p, float t)
{
    switch (a->effect) {
    case LOCAL_FOSSIL: {
        static const char *const rows[] = {
            "....11111....",
            "..115555511..",
            ".15522222551.",
            ".15255555251.",
            "1525522255251",
            "1525224525251",
            "1525525525251",
            ".15255552551.",
            ".13522225531.",
            "..133555331..",
            "...1123321...",
            ".....1221....",
        };
        DrawPropRows(view, p, rows, NELEMS(rows));
        break;
    }
    case LOCAL_LANTERN: {
        static const char *const rows[] = {
            ".2222222.",
            "294444492",
            "294555492",
            "245575542",
            "245777542",
            "245575542",
            "294555492",
            "294444492",
            "122222221",
            ".1111111.",
        };
        DrawPropRows(view, p, rows, NELEMS(rows));
        break;
    }
    case LOCAL_SNOWMAN: {
        static const char *const rows[] = {
            "......11111......",
            "......19991......",
            ".....1999991.....",
            "....111111111....",
            "....177777761....",
            "....171777161....",
            "....177334761....",
            "....167777661....",
            ".2...1999991...2.",
            "222.199199991.222",
            "..2179917166612..",
            "...17997777761...",
            "..1779977177661..",
            "..1777777777661..",
            "..1677777177661..",
            "...16677777661...",
            "....116666611....",
            "......11111......",
        };
        DrawPropRows(view, p, rows, NELEMS(rows));
        break;
    }
    case LOCAL_EGG: {
        static const char *const rows[] = {
            "....222....",
            "...27772...",
            "..2777772..",
            ".278877772.",
            ".288887782.",
            "27888777882",
            "27777777882",
            "27777887752",
            "25778888552",
            ".255588552.",
            "..2255522..",
            "....222....",
        };
        DrawPropRows(view, p, rows, NELEMS(rows));
        break;
    }
    case LOCAL_BOTTLE: {
        static const char *const rows[] = {
            "...232...",
            "..18881..",
            "...171...",
            "..18781..",
            ".1877681.",
            "187555681",
            "187575581",
            "186575581",
            "186555581",
            "188666881",
            ".1111111.",
        };
        DrawPropRows(view, p, rows, NELEMS(rows));
        break;
    }
    case LOCAL_CROSS:
        G3_Color(GX_RGB(28, 4, 2));
        for (int i = -1; i <= 1; i += 2) {
            WorldQuad(&view->origin, p, (Vec3) { 5, 0, 5 * i }, (Vec3) { -1, 0, i });
        }
        break;
    case LOCAL_CHEST: {
        static const char *const rows[] = {
            "..11111111111..",
            ".1543333333451.",
            "154433333334451",
            "144422222224441",
            "111111444111111",
            "144444515444441",
            "111111444111111",
            "144433333334441",
            "143433333334341",
            "144422222224441",
            ".1111111111111.",
        };
        DrawPropRows(view, p, rows, NELEMS(rows));
        break;
    }
    case LOCAL_FIREWORK:
        DrawFirework(view, p, a, t);
        break;
    case LOCAL_SLEEP:
        for (int i = 0; i < 2; i++) {
            float age = fmodf(t * 0.5f + i * 0.5f, 1);
            float x = 9 + roundf(age * 8), y = 31 + roundf(age * 15);
            G3_Color(GX_RGB(24, 28, 31));
            FacingRun(view, p, x, y, 5, 1);
            FacingRun(view, p, x, y + 4, 5, 1);
            for (int j = 1; j <= 3; j++) {
                FacingRun(view, p, x + j, y + j, 1, 1);
            }
        }
        break;
    case LOCAL_CAMP:
        // A pitched tent and the last embers in the fire ring.
        for (int y = 0; y < 15; y++) {
            int edge = 12 - y * 4 / 5;
            G3_Color(GX_RGB(13, 9, 5));
            FacingRun(view, p, -edge, y, 2 * edge + 1, 1);
            G3_Color(GX_RGB(26, 17, 7));
            FacingRun(view, p, 1 - edge, y, edge, 2);
            G3_Color(GX_RGB(30, 23, 12));
            FacingRun(view, p, 1, y, edge - 1, 2);
            if (y < 9) {
                G3_Color(GX_RGB(7, 5, 5));
                FacingRun(view, p, y / 2 - 5, y, 10 - y, 3);
            }
        }
        G3_Color(GX_RGB(9, 7, 6));
        FacingRun(view, p, -7, -2, 14, 2);
        G3_Color(GX_RGB(31, 10 + (int)(5 * sinf(6 * t)), 3));
        FacingRun(view, p, -3, -1, 5, 3);
        break;
    case LOCAL_PRINT:
        G3_Color(GX_RGB(10, 7, 5));
        for (int i = -1; i <= 1; i += 2) {
            Vec3 foot = { p.x + 4 * i, p.y, p.z + i };
            WorldQuad(&view->origin, foot, (Vec3) { 1.5f, 0, -0.5f }, (Vec3) { 0.4f, 0, 1 });
        }
        break;
    case LOCAL_METEOR:
        for (int i = 0; i < 13; i++) {
            G3_Color(GX_RGB(31 - i, 31 - i, 31));
            FacingRun(view, p, i * 2, i, 3, 1);
        }
        G3_Color(GX_RGB(31, 30, 18));
        FacingRun(view, p, -2, -1, 5, 1);
        FacingRun(view, p, -1, -2, 3, 1);
        break;
    case LOCAL_CRATE: {
        float bottom = (a->species ? 15 : 23) - a->dip;
        for (int row = 0; row < 8; row++) {
            G3_Color(row == 0 || row == 7 ? GX_RGB(9, 5, 3) : GX_RGB(25, 16, 7));
            FacingRun(view, p, -6, bottom + row, 12, 1);
            if (row > 0 && row < 7) {
                G3_Color(GX_RGB(12, 7, 4));
                FacingRun(view, p, -6, bottom + row, 2, 2);
                FacingRun(view, p, 4, bottom + row, 2, 2);
                FacingRun(view, p, row - 4, bottom + row, 2, 2);
            }
        }
        break;
    }
    case LOCAL_SPARKS:
    case LOCAL_STARS:
        for (int i = 0; i < 4; i++) {
            float angle = t * 3 + i * TAU / 4;
            float x = roundf(cosf(angle) * 11), y = 10 + roundf(sinf(angle) * 9);
            G3_Color(a->effect == LOCAL_SPARKS ? GX_RGB(31, 26, 3) : GX_RGB(31, 15, 26));
            FacingRun(view, p, x - 1, y, 3, 1);
            FacingRun(view, p, x, y + 1, 1, 1);
            FacingRun(view, p, x, y - 1, 1, 1);
            G3_Color(GX_RGB(31, 31, 27));
            FacingRun(view, p, x, y, 1, 2);
        }
        break;
    case LOCAL_DROPS:
        G3_Color(GX_RGB(15, 26, 31));
        for (int i = 0; i < 6; i++) {
            float age = fmodf(t * 2 + i / 6.0f, 1);
            float x = (i % 2 ? 1 : -1) * (5 + 6 * age);
            FacingRun(view, p, x, a->species ? 6 * sinf(age * TAU / 2) : 11 * (1 - age), 2, 1);
        }
        break;
    case LOCAL_EYES:
        for (int i = -1; i <= 1; i += 2) {
            G3_Color(GX_RGB(31, 16, 3));
            FacingRun(view, p, i * 3 - 1, 0, 3, 1);
            G3_Color(GX_RGB(31, 30, 15));
            FacingRun(view, p, i * 3, 1, 2, 1);
        }
        break;
    case LOCAL_SNOWBALL: {
        static const char *const rows[] = {
            "..6666..",
            ".677776.",
            "67777776",
            "67777776",
            "67777766",
            ".666666.",
            "..6666..",
        };
        p.y -= 3;
        DrawPropRows(view, p, rows, NELEMS(rows));
        break;
    }
    case LOCAL_FLASH: {
        float x = a->dir == DIR_WEST ? -9 : 9;
        G3_Color(GX_RGB(31, 31, 23));
        FacingRun(view, p, x - 5, 16, 11, 2);
        for (int i = -5; i <= 5; i++) {
            FacingRun(view, p, x, 16 + i, 1, 2);
            if (abs(i) < 3) {
                FacingRun(view, p, x - 2, 16 + i, 5, 2);
            }
        }
        break;
    }
    case LOCAL_PETALS:
    case LOCAL_DUST:
        for (int i = 0; i < 7; i++) {
            float age = fmodf(t * 0.65f + i / 7.0f, 1);
            BOOL dust = a->effect == LOCAL_DUST;
            float x = (i % 2 ? 1 : -1) * (4 + 11 * age);
            float y = dust ? 7 * sinf(age * TAU / 2) : (1 - age) * 23;
            G3_Color(dust ? GX_RGB(24, 17, 9) : GX_RGB(31, 13, 22));
            FacingRun(view, p, x, y, 3, 1);
            G3_Color(dust ? GX_RGB(30, 25, 16) : GX_RGB(31, 26, 28));
            FacingRun(view, p, x + 1, y + 1, 2, 1);
        }
        break;
    case LOCAL_NOTE: {
        float y = 22 + 10 * fmodf(t, 1);
        float x = 5 * sinf(t * 4);
        G3_Color(GX_RGB(26, 9, 22));
        FacingRun(view, p, x - 3, y, 4, 1);
        FacingRun(view, p, x - 3, y + 1, 4, 1);
        for (int i = 2; i < 7; i++) {
            FacingRun(view, p, x, y + i, 1, 1);
        }
        FacingRun(view, p, x, y + 6, 4, 1);
        break;
    }
    case LOCAL_WAKE:
        // The ripples stay at the surface when a fish leaps.
        p.y += 1 - a->lift;
        G3_Color(GX_RGB(24, 30, 31));
        for (int i = -1; i <= 1; i += 2) {
            float x = i * (7 + 3 * sinf(t * 5));
            FacingRun(view, p, x - 3, 0, 6, 2);
            FacingRun(view, p, x - 1, 1, 2, 2);
        }
        break;
    case LOCAL_BEACON:
        for (int i = -3; i <= 3; i++) {
            G3_Color(abs(i) < 2 ? GX_RGB(31, 31, 20) : GX_RGB(31, 19, 3));
            FacingRun(view, p, abs(i) - 3, i, 7 - 2 * abs(i), 1);
        }
        break;
    case LOCAL_BALL:
        G3_Color(GX_RGB(31, 31, 31));
        FacingRun(view, p, -1, -2, 3, 1);
        FacingRun(view, p, -2, -1, 5, 1);
        G3_Color(GX_RGB(5, 5, 7));
        FacingRun(view, p, -2, 0, 5, 1);
        G3_Color(GX_RGB(31, 4, 4));
        FacingRun(view, p, -2, 1, 5, 1);
        FacingRun(view, p, -1, 2, 3, 1);
        break;
    case LOCAL_SANDCASTLE:
        for (int i = -1; i <= 1; i++) {
            int height = i ? 6 : 10;
            float x = 5 * i;
            for (int y = 0; y < height; y++) {
                G3_Color(y == height - 1 ? GX_RGB(31, 26, 16) : GX_RGB(25, 16, 8));
                FacingRun(view, p, x - 2, y, 5, 1);
                G3_Color(GX_RGB(30, 22, 12));
                FacingRun(view, p, x - 2, y, 3, 2);
            }
        }
        G3_Color(GX_RGB(12, 8, 6));
        for (int i = 0; i < 4; i++) {
            FacingRun(view, p, -1, i, 3, 3);
        }
        break;
    case LOCAL_SHELL:
        G3_Color(GX_RGB(27, 13, 9));
        FacingRun(view, p, -2, 0, 5, 1);
        G3_Color(GX_RGB(31, 25, 22));
        FacingRun(view, p, -3, 1, 7, 1);
        FacingRun(view, p, -2, 2, 5, 1);
        G3_Color(GX_RGB(31, 31, 31));
        FacingRun(view, p, -1, 3, 2, 1);
        break;
    case LOCAL_SIGH:
        G3_Color(GX_RGB(12, 12, 18));
        for (int i = 0; i < 3; i++) {
            FacingRun(view, p, -5 + i * 4, 26, 2, 1);
            FacingRun(view, p, -5 + i * 4, 27, 2, 1);
        }
        break;
    }
}

// Scenery yields to the player, story characters and real encounters.
static float Clearance(FieldSystem *field, Vec3 p)
{
    float distance = 16;
    int index = 0;
    MapObject *other;
    while (MapObjectMan_FindObjectWithStatus(field->mapObjMan, &other, &index, MAP_OBJ_STATUS_0)) {
        VecFx32 pos;
        MapObject_GetPosPtr(other, &pos);
        float dx = pos.x / (float)FX32_ONE - p.x, dz = pos.z / (float)FX32_ONE - p.z;
        if (fabsf(dx) < 16 && fabsf(dz) < 16 && fabsf(pos.y / (float)FX32_ONE - p.y) < 12 && !MapObject_IsHidden(other)) {
            distance = fminf(distance, sqrtf(dx * dx + dz * dz));
        }
    }
    return Smooth(5, 15, distance);
}

// Match map objects' camera depth while keeping the sprite anchored at its feet.
static void PushActorProjection(const FieldSystem *field)
{
    MtxFx44 projection = field->npcSceneProjectionMatrix;
    fx32 offset = FX_Mul(field->npcSceneViewMatrix._22, FIELD_BILLBOARD_Z_OFFSET);
    projection._32 += FX_Mul(projection._22, FIELD_EFFECT_DEPTH_BIAS + offset);
    projection._33 += FX_Mul(projection._23, offset);
    G3_MtxMode(GX_MTXMODE_PROJECTION);
    G3_PushMtx();
    G3_LoadMtx44(&projection);
    G3_MtxMode(GX_MTXMODE_POSITION_VECTOR);
}

static BOOL DrawActor(FieldSystem *field, const SpriteView *view, const LocalSceneActor *a, int slot, float t)
{
    Vec3 p = { (a->x + 0.5f) * 16, 0, (a->z + 0.5f) * 16 };
    // Always use the upper deck on Cycling Road, even when seen from below.
    float hint = sMap == MAP_HEADER_ROUTE_206 ? 200 : view->origin.y;
    if (fabsf(view->origin.x - p.x) > VERTEX_REACH || fabsf(view->origin.z - p.z) > VERTEX_REACH || !GroundHeight(field, p.x, p.z, hint, &p.y)) {
        return FALSE;
    }
    BOOL swimming = a->effect == LOCAL_WAKE;
    if (swimming || a->effect == LOCAL_LANTERN) {
        p.y = fmaxf(p.y, FIELD_SEA_LEVEL);
    }
    Vec3 ground = p;
    p.y += a->lift;
    if (!InReach(view, p) || !PointVisible(field, p)) {
        return FALSE;
    }
    BOOL prop = !a->graphics && !a->species;
    LocalArt *art = &sArt[slot];
    int alpha = (int)(31 * (1 - a->fade) * (prop ? 1 : Clearance(field, p)));
    if (!alpha) {
        return FALSE;
    }
    if (!prop) {
        if (!LoadArt(art, MapObjectMan_GetNARC(field->mapObjMan), a)) {
            return FALSE;
        }
        if (!swimming && alpha >= 16) {
            DrawFootShadow(view, ground, a->lift, 38 + slot);
        }

        PushActorProjection(field);
    }
    BOOL halo = a->effect == LOCAL_EYES || a->effect == LOCAL_BEACON || a->effect == LOCAL_LANTERN;
    if (halo) {
        SIM_SetFieldEffect(7, 0.6f);
        G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, 38 + slot, alpha < 30 ? alpha : 30, GX_POLYGON_ATTR_MISC_FOG);
        G3_Color(GX_RGB(31, 12, 1));
        G3_Begin(GX_BEGIN_QUADS);
        WorldQuad(&view->origin, p, (Vec3) { 9, 0, 0 }, (Vec3) { 0, 5, 0 });
        G3_End();
    }
    if (halo || a->effect == LOCAL_FIREWORK) {
        SIM_SetFieldEmissiveEffect(10, 1, a->effect == LOCAL_LANTERN ? 0.12f : 1);
    } else {
        SIM_SetFieldEffect(0, 0);
    }
    G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, 44 + slot, alpha, GX_POLYGON_ATTR_MISC_FOG);
    G3_Begin(GX_BEGIN_QUADS);
    if (!prop) {
        const SpriteFrame *frame = &art->frames[a->dir][a->frame];
        for (int i = 0; i < frame->count; i++) {
            const Run *run = &frame->runs[i];
            float y = art->feet - run->y - 1;
            float dip = a->dip * Smooth(2, 10, y);
            G3_Color(a->effect == LOCAL_SILHOUETTE ? GX_RGB(6, 5, 12) : Lit(view, art->colors[run->color]));
            FacingRun(view, p, run->x - art->side / 2, y - dip, run->length, 0);
        }
    }
    DrawEffect(view, a, p, t);
    G3_End();
    if (!prop) {
        G3_MtxMode(GX_MTXMODE_PROJECTION);
        G3_PopMtx(1);
        G3_MtxMode(GX_MTXMODE_POSITION_VECTOR);
    }
    return TRUE;
}

static LocalConditions Conditions(FieldSystem *field, int map, int weather, int day)
{
    const GameTime *now = SaveData_GetGameTime(field->saveData);
    LocalConditions conditions = {
        .hour = now->time.hour,
        .month = now->date.month,
        .weather = weather,
        .sprites = FollowerAssets_Ready(),
        .variant = SIM_Config_prj_GetConfig()->varyLocalScenes ? LocalScenes_DailyVariant(map, day) : 0,
    };
    if ((map != MAP_HEADER_VALLEY_WINDWORKS_OUTSIDE && map != MAP_HEADER_PASTORIA_CITY
            && !(map == MAP_HEADER_ROUTE_213 && SIM_Config_prj_GetConfig()->rareWorldEvents)) || !PortOptions_MovingWeather()) {
        return conditions;
    }

    // Sample the weather either side of arrival, even if the player was indoors.
    static s64 lastMinute = -1;
    static int lastMap, lastWeather;
    static BOOL gathering;
    s64 minute = MovingWeather_Now(field) / 60;
    BOOL forecast = map == MAP_HEADER_VALLEY_WINDWORKS_OUTSIDE;
    if (lastMinute != minute || lastMap != map || lastWeather != weather) {
        lastMinute = minute;
        lastMap = map;
        lastWeather = weather;
        gathering = FALSE;
        for (int minutes = 5; minutes <= 60; minutes += 5) {
            int sample = FieldSystem_GetWeatherAhead(field, map, (forecast ? minutes : -minutes) * 60);
            if (sample == OVERWORLD_WEATHER_THUNDERSTORM || (!forecast && sample == OVERWORLD_WEATHER_HEAVY_RAIN)) {
                gathering = TRUE;
                break;
            }
        }
    }
    conditions.stormSoon = forecast && gathering;
    conditions.afterRain = !forecast && gathering;
    return conditions;
}

int LocalScenes_Draw(FieldSystem *field, int weather, float time)
{
    sVisible.count = 0;
    if (!field->mapObjMan || !MapObjectMan_IsDrawInitialized(field->mapObjMan)
        || field->processManager->pause) {
        return 0;
    }
    sOwner = field;
    sMap = field->location->mapHeaderID;
    if (sMap == MAP_HEADER_SPRING_PATH && !SystemVars_CheckHiddenLocation(SaveData_GetVarsFlags(field->saveData), HIDDEN_LOCATION_SPRING_PATH)) {
        return 0;
    }
    const SIM_Config_prj_type *config = SIM_Config_prj_GetConfig();
    int day = RTC_ConvertDateToDay(&SaveData_GetGameTime(field->saveData)->date);
    LocalConditions now = Conditions(field, sMap, weather, day);
    int event = config->rareWorldEvents ? RareEvents_Find(sMap, day, now) : RARE_NONE;
    if (sVisit.owner != field || sVisit.event != event || sVisit.day != day || time < sVisit.time) {
        sVisit.owner = field;
        sVisit.event = event;
        sVisit.day = day;
        sVisit.approached = -1;
        sVisit.first = FALSE;
        sVisit.trail = FALSE;
    }
    sVisit.time = time;
    LocalScene scene = { 0 };
    if (event) {
        float elapsed = sVisit.approached < 0 ? -1 : time - sVisit.approached;
        RareEvents_Plan(&scene, event, now.sprites, time, elapsed, sVisit.trail);
    } else if (config->localScenes) {
        LocalScenes_Plan(&scene, sMap, now, time);
    }
    if (!scene.count) {
        return 0;
    }
    sVisible.event = scene.event;
    sVisible.name = scene.name;
    SpriteView view = BeginSpriteView(field);
    for (int i = 0; i < scene.count; i++) {
        if (DrawActor(field, &view, &scene.actors[i], i, time)) {
            sVisible.actors[sVisible.count++] = scene.actors[i];
        }
    }
    if (sVisit.first && time - sVisit.approached < 1.2f && sVisible.count) {
        const LocalSceneActor *a = &sVisible.actors[0];
        LocalSceneActor glint = { .x = a->x, .z = a->z, .lift = a->lift + 15 + 8 * (time - sVisit.approached), .effect = LOCAL_SPARKS };
        DrawActor(field, &view, &glint, 0, time);
    }
    EndWorldParticles();
    return sVisible.count;
}
