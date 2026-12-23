#include "port/visuals/field_tracks.h"

#include <string.h>

#include "generated/species.h"

#include "applications/pokedex/footprint.h"

#include "port/gameplay/port_options.h"
#include "port/gameplay/wild_scenes.h"
#include "port/gameplay/wild_tracks.h"

#include "field_world_particles.h"
#include "graphics.h"
#include "heap.h"

// The Pokédex's picture of one foot, toes up, as two rows of tiles: the lower half comes first.
#define ART_SIZE    16
#define ART_TILES   8
#define TILE_BYTES  32
#define RECT_LIMIT  64
#define ART_LIMIT   4
#define AGES        4 // Steps of opacity from the oldest print to the freshest
#define REACH       480 // World units from the player that G3's vertices can span
#define FOOT_LENGTH 9.0f // World units; a tile has 16
#define GIANT_FOOT  15.0f
#define DARK_ID     52 // Polygon IDs. Prints share them, so that overlapping ones don't add up.
#define LIGHT_ID    53

typedef struct {
    u8 x, y, width, height;
} Rect;

typedef struct {
    u16 species;
    u8 count; // 0: no art
    float middleX, middleY;
    float size; // Of its longer side
    Rect rects[RECT_LIMIT];
} FootArt;

static FootArt sArt[ART_LIMIT];
static int sNextArt;

static BOOL Texel(const u8 *tiles, int x, int y)
{
    int tile = (y < 8 ? 4 : 0) + x / 8;
    return tiles[tile * TILE_BYTES + y % 8 * 4 + x % 8 / 2] >> (x & 1) * 4 & 15;
}

// Covers the print with as few rectangles as a simple search finds.
static void Trace(const u8 *tiles, FootArt *art)
{
    BOOL left[ART_SIZE][ART_SIZE];
    int minX = ART_SIZE, minY = ART_SIZE, maxX = -1, maxY = -1;
    for (int y = 0; y < ART_SIZE; y++) {
        for (int x = 0; x < ART_SIZE; x++) {
            left[y][x] = Texel(tiles, x, y);
            if (left[y][x]) {
                minX = x < minX ? x : minX;
                maxX = x > maxX ? x : maxX;
                minY = y < minY ? y : minY;
                maxY = y > maxY ? y : maxY;
            }
        }
    }
    art->middleX = (minX + maxX + 1) / 2.0f;
    art->middleY = (minY + maxY + 1) / 2.0f;
    art->size = maxX - minX > maxY - minY ? maxX - minX + 1 : maxY - minY + 1;
    for (int y = 0; y < ART_SIZE; y++) {
        for (int x = 0; x < ART_SIZE; x++) {
            if (!left[y][x] || art->count == RECT_LIMIT) {
                continue;
            }
            int width = 1, height = 1;
            while (x + width < ART_SIZE && left[y][x + width]) {
                width++;
            }
            for (BOOL full = TRUE; full && y + height < ART_SIZE;) {
                for (int i = 0; i < width; i++) {
                    full &= left[y + height][x + i];
                }
                height += full;
            }
            for (int i = 0; i < width * height; i++) {
                left[y + i / width][x + i % width] = FALSE;
            }
            art->rects[art->count++] = (Rect) { x, y, width, height };
        }
    }
}

static const FootArt *GetArt(int species)
{
    for (int i = 0; i < ART_LIMIT; i++) {
        if (sArt[i].species == species) {
            return &sArt[i];
        }
    }
    FootArt *art = &sArt[sNextArt];
    sNextArt = (sNextArt + 1) % ART_LIMIT;
    memset(art, 0, sizeof(*art));
    art->species = species;
    NNSG2dCharacterData *characters;
    void *file = Graphics_GetCharData(GetPokedexFootprintsNarcID(), GetSpeciesFootprintTiles(species), TRUE, &characters, HEAP_ID_FIELD1);
    if (file != NULL) {
        if (characters->szByte >= ART_TILES * TILE_BYTES) {
            Trace(characters->pRawData, art);
        }
        Heap_Free(file);
    }
    return art;
}

static void DrawFoot(const Vec3 *origin, const FootArt *art, const WildTrackPrint *print, float scale, float shiftX, float shiftZ, float lift)
{
    float dx = print->headingX, dz = print->headingZ;
    for (int i = 0; i < art->count; i++) {
        const Rect *rect = &art->rects[i];
        float across = (rect->x + rect->width / 2.0f - art->middleX) * scale, along = (art->middleY - rect->y - rect->height / 2.0f) * scale;
        across = print->left ? -across : across;
        Vec3 center = { print->x - dz * across + dx * along + shiftX, print->y + lift, print->z + dx * across + dz * along + shiftZ };
        float halfWidth = rect->width * scale / 2, halfHeight = rect->height * scale / 2;
        WorldQuad(origin, center, (Vec3) { -dz * halfWidth, 0, dx * halfWidth }, (Vec3) { dx * halfHeight, 0, dz * halfHeight });
    }
}

static GXRgb Color(int ground, BOOL lit, Vec3 light)
{
    static const u8 colors[][2][3] = {
        [WILD_TRACK_SNOW] = { { 9, 14, 24 }, { 31, 31, 31 } },
        [WILD_TRACK_SAND] = { { 15, 10, 5 }, { 31, 30, 25 } },
        [WILD_TRACK_MUD] = { { 2, 2, 3 }, { 16, 17, 17 } },
    };
    const u8 *color = colors[ground][lit];
    return GX_RGB((int)(color[0] * light.x), (int)(color[1] * light.y), (int)(color[2] * light.z));
}

static int DrawTrail(const FieldSystem *field, const Vec3 *origin, const WildTrail *trail, Vec3 light, float sun)
{
    static const float darkness[] = { [WILD_TRACK_SNOW] = 0.70f, [WILD_TRACK_SAND] = 0.45f, [WILD_TRACK_MUD] = 0.55f };
    BOOL visible[WILD_TRACK_PRINTS];
    int drawn = 0;
    for (int i = 0; i < trail->count; i++) {
        const WildTrackPrint *print = &trail->prints[i];
        visible[i] = fabsf(print->x - origin->x) < REACH && fabsf(print->z - origin->z) < REACH && fabsf(print->y - origin->y) < REACH
            && PointVisible(field, (Vec3) { print->x, print->y, print->z });
        drawn += visible[i];
    }
    const FootArt *art = drawn != 0 ? GetArt(trail->species) : NULL;
    if (art == NULL || art->count == 0) {
        return 0;
    }
    float scale = (trail->large ? GIANT_FOOT : FOOT_LENGTH) / art->size;
    for (int pass = 0; pass < 2; pass++) {
        for (int age = 0; age < AGES; age++) {
            int first = trail->count * age / AGES, end = trail->count * (age + 1) / AGES;
            float fresh = 0.45f + 0.55f * (age + 1) / AGES;
            int ground = trail->prints[first].ground;
            // The far edge of the hollow catches the light; the rest of it lies in the shade.
            SIM_SetFieldEffect(8, pass == 0 ? 0.55f * fresh * sun : darkness[ground] * fresh);
            G3_PolygonAttr(GX_LIGHTMASK_NONE, GX_POLYGONMODE_MODULATE, GX_CULL_NONE, pass == 0 ? LIGHT_ID : DARK_ID, 31, GX_POLYGON_ATTR_MISC_FOG);
            G3_Color(Color(ground, pass == 0, light));
            G3_Begin(GX_BEGIN_QUADS);
            for (int i = first; i < end; i++) {
                if (visible[i]) {
                    DrawFoot(origin, art, &trail->prints[i], scale, 0, pass == 0 ? 0.9f : 0, pass == 0 ? 0.6f : 0.7f);
                }
            }
            G3_End();
        }
    }
    return drawn;
}

int FieldTracks_Draw(FieldSystem *field, float sun)
{
    if (!PortOptions_LivingWorld() || !PortOptions_OverworldEncountersEnabled()) {
        return 0;
    }
    const WildTrail *trails[WILD_TRACK_TRAILS + 1];
    int count = 0, drawn = 0;
    for (int i = 0; i < WILD_TRACK_TRAILS; i++) {
        trails[count] = WildTracks_Get(i);
        count += trails[count] != NULL;
    }
    trails[count] = WildScenes_GetTrail();
    count += trails[count] != NULL;
    if (count == 0) {
        return 0;
    }
    Vec3 origin = BeginWorldParticles(field);
    Vec3 light = AreaLight(field);
    for (int i = 0; i < count; i++) {
        drawn += DrawTrail(field, &origin, trails[i], light, sun);
    }
    EndWorldParticles();
    return drawn;
}
