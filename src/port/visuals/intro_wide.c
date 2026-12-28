#include "port/visuals/intro_wide.h"

#include <math.h>
#include <nnsys.h>
#include <simulator/sim.h>
#include <string.h>

#include "constants/narc.h"

#include "port/visuals/field_land_model.h"

#include "hardware_palette.h"
#include "heap.h"
#include "narc.h"

#include "res/field/props/models/prop_models.naix"

enum {
    NATIVE_WIDTH = 256,
    NATIVE_COLS = 32,
    ROWS = 24,
    BLOCK_ENTRIES = 32 * 32,
    WIDE_COLS = 64,
    MAX_SIDE_COLS = 12, // The view is at most 448 dots wide.
    TILE_SIZE = 64, // 256 colors
    MAX_TILES = 1024,
    FLIP_H = 1 << 10,

    TV_LAYER_FRAME = BG_LAYER_MAIN_0,
    TV_LAYER_SCANLINES = BG_LAYER_MAIN_1,
    TV_LAYER_PICTURE = BG_LAYER_MAIN_3,

    FRAME_CORNER_COLS = 3,
    FRAME_MIDDLE_COL = 15, // Same art on every column between the corners.
    FRAME_SOLID_ROW = 12, // Column 0 is plain frame color here.

    // Tile rows of the picture's left side, by what is in them.
    ROW_GRASS = 11,
    ROW_BOTTOM_TREES = 17,
    // Spacing of the trees along the bottom, in dots.
    BOTTOM_TREE_PERIOD = 36,
    TOP_TREE_PERIOD = 32,
    TOP_TREE_GAP = 24,

    // The right edge cuts Sandgem's Pokémon Center off left of its entrance.
    // The entrance is drawn from the building's model, and the side after it is
    // the picture's own mirrored, up to the fence. The trees then start in a gap.
    CENTER_LEFT = NATIVE_WIDTH - 1,
    CENTER_WIDTH = 34,
    CENTER_HEIGHT = 88,
    CENTER_BACK_ROW = 50, // Trees show behind the roof above this, grass below.
    CENTER_SIDE_WIDTH = 35,
    GRASS_LEFT = 239,
    GRASS_PERIOD = 16,

    FIRST_PICTURE_COLOR = 32, // The other layers use the colors before.
    NUM_COLORS = 256,
    CLOSE_COLOR = 3, // Squared distance
};

// The picture is drawn without perspective: a dot is one unit across, and
// height and depth are this long on it.
#define CENTER_ORIGIN_Y    61.0f
#define CENTER_HEIGHT_DOTS 0.54f
#define CENTER_DEPTH_DOTS  0.82f
#define CENTER_DOOR_DEPTH  19.0f

typedef struct {
    const NNSG3dResTex *texture;
    float doorDepth;
    float depths[CENTER_HEIGHT][CENTER_WIDTH];
    u16 colors[CENTER_HEIGHT][CENTER_WIDTH];
    BOOL isDrawn[CENTER_HEIGHT][CENTER_WIDTH];
    u8 pixels[CENTER_HEIGHT][CENTER_WIDTH];
} PokemonCenter;

static BOOL sTvActive = FALSE;

void IntroWide_BeginSpeech(void)
{
    SIM_SetMenuBackground(FALSE, GX_PLANEMASK_BG3, SIM_MENU_BACKGROUND_EXTEND_EDGES);
}

void IntroWide_EndSpeech(void)
{
    SIM_SetMenuBackground(FALSE, 0, SIM_MENU_BACKGROUND_EXTEND_EDGES);
}

BOOL IntroWide_BeginTv(void)
{
    if (SIM_SetWideUI(TRUE) <= NATIVE_WIDTH) {
        SIM_SetWideUI(FALSE);
        return FALSE;
    }
    sTvActive = TRUE;
    return TRUE;
}

// Columns left of the native screen are the end of the 512-dot screen.
static u16 *MapEntry(u16 *tilemap, int col, int row)
{
    col &= WIDE_COLS - 1;
    return &tilemap[(col / 32) * BLOCK_ENTRIES + row * 32 + col % 32];
}

static void WidenFrame(BgConfig *bgConfig, int sideCols)
{
    u16 *tilemap = Bg_GetTilemapBuffer(bgConfig, TV_LAYER_FRAME);
    int right = NATIVE_COLS + sideCols - 1;

    u16 solid = *MapEntry(tilemap, 0, FRAME_SOLID_ROW);

    for (int row = 0; row < ROWS; row++) {
        u16 native[NATIVE_COLS];

        memcpy(native, MapEntry(tilemap, 0, row), sizeof(native));
        for (int col = -NATIVE_COLS / 2; col < NATIVE_COLS + NATIVE_COLS / 2; col++) {
            int fromLeft = col + sideCols, fromRight = right - col;
            u16 entry = native[FRAME_MIDDLE_COL];

            if (fromLeft < 0 || fromRight < 0) {
                entry = solid;
            } else if (fromLeft < FRAME_CORNER_COLS) {
                entry = native[fromLeft];
            } else if (fromRight < FRAME_CORNER_COLS) {
                entry = native[NATIVE_COLS - 1 - fromRight];
            }
            *MapEntry(tilemap, col, row) = entry;
        }
    }
    Bg_CopyTilemapBufferToVRAM(bgConfig, TV_LAYER_FRAME);
}

static void WidenScanlines(BgConfig *bgConfig)
{
    u16 *tilemap = Bg_GetTilemapBuffer(bgConfig, TV_LAYER_SCANLINES);

    memcpy(tilemap + BLOCK_ENTRIES, tilemap, BLOCK_ENTRIES * sizeof(u16));
    Bg_CopyTilemapBufferToVRAM(bgConfig, TV_LAYER_SCANLINES);
}

static float Side(const FieldLandPoint *a, const FieldLandPoint *b, float x, float y)
{
    return (b->x - a->x) * (y - a->y) - (b->y - a->y) * (x - a->x);
}

// The picture leaves the roof as bright as its texture and shades the walls.
// Returns FALSE where the texture is see-through.
static BOOL ShadeTexel(const NNSG3dResTex *texture, BOOL isWall, float u, float v, u16 *shaded)
{
    static const NNSG3dResName sWall = { .name = "pcwall" }, sRoof = { .name = "pcloof" };
    static const NNSG3dResName sWallPalette = { .name = "pcwall_pl" }, sRoofPalette = { .name = "pcloof_pl" };

    const NNSG3dResDictTexData *image = NNS_G3dGetTexDataByName(texture, isWall ? &sWall : &sRoof);
    const NNSG3dResDictPlttData *palette = NNS_G3dGetPlttDataByName(texture, isWall ? &sWallPalette : &sRoofPalette);

    if (image == NULL || palette == NULL || (image->texImageParam >> 26 & 7) != GX_TEXFMT_PLTT16) {
        return FALSE;
    }

    int width = 8 << (image->texImageParam >> 20 & 7), height = 8 << (image->texImageParam >> 23 & 7);
    int texel = ((int)floorf(v) & (height - 1)) * width + ((int)floorf(u) & (width - 1));
    const u8 *texels = (const u8 *)texture + texture->texInfo.ofsTex + ((image->texImageParam & 0xffff) << 3);
    const u16 *colors = (const u16 *)((const u8 *)texture + texture->plttInfo.ofsPlttData + (palette->offset << 3));
    int index = texels[texel / 2] >> (texel & 1) * 4 & 15;
    int light = isWall ? 21 : 30;

    if (index == 0 && (image->texImageParam >> 29 & 1)) {
        return FALSE;
    }

    u16 color = colors[index];

    *shaded = GX_RGB((color & 31) * light / 32, (color >> 5 & 31) * light / 32, (color >> 10 & 31) * light / 32);
    return TRUE;
}

static void DrawCenterTriangle(void *user, const char *material, const FieldLandPoint points[3])
{
    PokemonCenter *center = user;
    FieldLandPoint p[3];

    if (strcmp(material, "h_kage") == 0) { // Its shadow is in the picture.
        return;
    }

    for (int i = 0; i < 3; i++) {
        float z = points[i].z + center->doorDepth;

        p[i].x = points[i].x + CENTER_WIDTH / 2;
        p[i].y = CENTER_ORIGIN_Y - points[i].y * CENTER_HEIGHT_DOTS + z * CENTER_DEPTH_DOTS;
        p[i].z = points[i].y * CENTER_DEPTH_DOTS + z * CENTER_HEIGHT_DOTS;
        p[i].u = points[i].u;
        p[i].v = points[i].v;
    }

    float area = Side(&p[0], &p[1], p[2].x, p[2].y);
    BOOL isWall = strcmp(material, "pc_1") == 0 || strcmp(material, "pc_door") == 0;

    if (fabsf(area) < 0.001f) {
        return;
    }

    for (int y = 0; y < CENTER_HEIGHT; y++) {
        for (int x = 0; x < CENTER_WIDTH; x++) {
            float a = Side(&p[1], &p[2], x + 0.5f, y + 0.5f) / area;
            float b = Side(&p[2], &p[0], x + 0.5f, y + 0.5f) / area;
            float c = 1.0f - a - b;
            float depth = a * p[0].z + b * p[1].z + c * p[2].z;

            if (a < 0 || b < 0 || c < 0 || (center->isDrawn[y][x] && depth <= center->depths[y][x])) {
                continue;
            }

            float u = a * p[0].u + b * p[1].u + c * p[2].u;
            float v = a * p[0].v + b * p[1].v + c * p[2].v;

            if (ShadeTexel(center->texture, isWall, u, v, &center->colors[y][x])) {
                center->isDrawn[y][x] = TRUE;
                center->depths[y][x] = depth;
            }
        }
    }
}

static void DrawCenterModel(PokemonCenter *center, int modelID, float doorDepth, enum HeapID heapID)
{
    NNSG3dResFileHeader *file = NARC_AllocAndReadWholeMemberByIndexPair(NARC_INDEX_FIELDDATA__BUILD_MODEL__BUILD_MODEL, modelID, heapID);

    center->texture = NNS_G3dGetTex(file);
    center->doorDepth = doorDepth;
    if (center->texture != NULL) {
        FieldLandModel_VisitProp(NNS_G3dGetMdlByIdx(NNS_G3dGetMdlSet(file), 0), DrawCenterTriangle, center);
    }
    Heap_Free(file);
}

static int ColorDistance(u16 a, u16 b)
{
    int red = (a & 31) - (b & 31), green = (a >> 5 & 31) - (b >> 5 & 31), blue = (a >> 10 & 31) - (b >> 10 & 31);

    return red * red + green * green + blue * blue;
}

// The picture's color closest to this one. When none is close, the color takes
// the place of one that the picture does not use.
static u8 MatchColor(u16 *palette, BOOL *isUsed, u16 color)
{
    int best = -1, unused = -1;

    for (int i = FIRST_PICTURE_COLOR; i < NUM_COLORS; i++) {
        if (!isUsed[i]) {
            unused = i;
        } else if (best < 0 || ColorDistance(palette[i], color) < ColorDistance(palette[best], color)) {
            best = i;
        }
    }

    if (unused >= 0 && (best < 0 || ColorDistance(palette[best], color) > CLOSE_COLOR)) {
        palette[unused] = color;
        isUsed[unused] = TRUE;
        best = unused;
    }
    return best;
}

static PokemonCenter *DrawPokemonCenter(const u8 *tiles, int numTiles, enum HeapID heapID)
{
    PokemonCenter *center = Heap_Alloc(heapID, sizeof(PokemonCenter));
    u16 palette[NUM_COLORS];
    BOOL isUsed[NUM_COLORS] = { FALSE };

    memset(center, 0, sizeof(PokemonCenter));
    DrawCenterModel(center, prop_model_004_nsbmd, 0.0f, heapID);
    DrawCenterModel(center, pokecenter_door_nsbmd, CENTER_DOOR_DEPTH, heapID);

    memcpy(palette, GetHardwareMainBgPaletteAddress(), sizeof(palette));
    for (int i = 0; i < numTiles * TILE_SIZE; i++) {
        isUsed[tiles[i]] = TRUE;
    }

    for (int y = 0; y < CENTER_HEIGHT; y++) {
        for (int x = 0; x < CENTER_WIDTH; x++) {
            if (center->isDrawn[y][x]) {
                center->pixels[y][x] = MatchColor(palette, isUsed, center->colors[y][x]);
            }
        }
    }
    Bg_LoadPalette(TV_LAYER_PICTURE, palette, sizeof(palette), 0);
    return center;
}

static u8 NativePixel(u16 *tilemap, const u8 *tiles, int x, int y)
{
    u16 entry = *MapEntry(tilemap, x / 8, y / 8);

    return tiles[(entry & (MAX_TILES - 1)) * TILE_SIZE + (y % 8) * 8 + x % 8];
}

// The parts drawn dot by dot. The native screen's outermost columns are a dark
// outline that the frame used to hide, so they count as outside.
static u8 PicturePixel(u16 *tilemap, const u8 *tiles, const PokemonCenter *center, int x, int y)
{
    if (x < 0) {
        x = (x + BOTTOM_TREE_PERIOD * 4) % BOTTOM_TREE_PERIOD;
    } else if (x >= CENTER_LEFT + CENTER_WIDTH) {
        int beyond = x - CENTER_LEFT - CENTER_WIDTH;

        x = beyond < CENTER_SIDE_WIDTH ? CENTER_LEFT - 1 - beyond : (beyond - CENTER_SIDE_WIDTH + TOP_TREE_GAP) % TOP_TREE_PERIOD;
    } else if (x >= CENTER_LEFT) {
        if (y < CENTER_HEIGHT && center->isDrawn[y][x - CENTER_LEFT]) {
            return center->pixels[y][x - CENTER_LEFT];
        }
        x = y < CENTER_BACK_ROW ? NATIVE_WIDTH - TOP_TREE_PERIOD + x % TOP_TREE_PERIOD : GRASS_LEFT + x % GRASS_PERIOD;
    }

    x = x < 1 ? 1 : (x >= CENTER_LEFT ? CENTER_LEFT - 1 : x);
    return NativePixel(tilemap, tiles, x, y);
}

static void WidenPicture(BgConfig *bgConfig, int sideCols, enum HeapID heapID)
{
    u16 *tilemap = Bg_GetTilemapBuffer(bgConfig, TV_LAYER_PICTURE);
    u8 *tiles = Heap_Alloc(heapID, MAX_TILES * TILE_SIZE);
    int numTiles = NATIVE_COLS * ROWS;

    memcpy(tiles, Bg_GetCharPtr(TV_LAYER_PICTURE), numTiles * TILE_SIZE);

    PokemonCenter *center = DrawPokemonCenter(tiles, numTiles, heapID);

    for (int y = 0; y < ROWS * 8; y++) {
        for (int x = 0; x < NATIVE_WIDTH; x += NATIVE_WIDTH - 1) {
            u16 entry = *MapEntry(tilemap, x / 8, y / 8);
            tiles[(entry & (MAX_TILES - 1)) * TILE_SIZE + (y % 8) * 8 + x % 8] = PicturePixel(tilemap, tiles, center, x, y);
        }
    }

    for (int side = 0; side < sideCols * 2; side++) {
        BOOL isLeft = side < sideCols;
        int col = isLeft ? -1 - side : NATIVE_COLS + side - sideCols;

        for (int row = 0; row < ROWS; row++) {
            // The frame covers the first row.
            BOOL isDrawn = isLeft ? row >= ROW_BOTTOM_TREES : row > 0 && row < ROW_GRASS;

            if (isDrawn && numTiles < MAX_TILES) {
                u8 *tile = tiles + numTiles * TILE_SIZE;

                for (int i = 0; i < TILE_SIZE; i++) {
                    tile[i] = PicturePixel(tilemap, tiles, center, col * 8 + i % 8, row * 8 + i / 8);
                }
                *MapEntry(tilemap, col, row) = numTiles++;
            } else if (isLeft) {
                // Trees, fence and grass repeat every four tiles.
                *MapEntry(tilemap, col, row) = *MapEntry(tilemap, col & 3, row);
            } else {
                // Back and forth over the last four tiles of path and grass.
                int step = (col - NATIVE_COLS) & 7;
                BOOL isMirrored = step < 4;
                int source = isMirrored ? NATIVE_COLS - 1 - step : NATIVE_COLS - 8 + step;

                *MapEntry(tilemap, col, row) = *MapEntry(tilemap, source, row) ^ (isMirrored ? FLIP_H : 0);
            }
        }
    }

    Bg_LoadTiles(bgConfig, TV_LAYER_PICTURE, tiles, numTiles * TILE_SIZE, 0);
    Bg_CopyTilemapBufferToVRAM(bgConfig, TV_LAYER_PICTURE);
    Heap_Free(center);
    Heap_Free(tiles);
}

void IntroWide_SetupTv(BgConfig *bgConfig, enum HeapID heapID)
{
    if (!sTvActive) {
        return;
    }

    int side = ((int)SIM_SetWideUI(TRUE) - NATIVE_WIDTH) / 2;
    // The frame sits on whole tiles; a rest shows as a slightly thicker edge.
    int frameCols = side / 8;

    WidenFrame(bgConfig, frameCols < MAX_SIDE_COLS ? frameCols : MAX_SIDE_COLS);
    WidenScanlines(bgConfig);
    WidenPicture(bgConfig, MAX_SIDE_COLS, heapID);
}

void IntroWide_EndTv(void)
{
    if (sTvActive) {
        SIM_SetWideUI(FALSE);
        sTvActive = FALSE;
    }
}
