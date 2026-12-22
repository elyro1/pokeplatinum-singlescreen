#include "port/visuals/intro_wide.h"

#include <simulator/sim.h>
#include <string.h>

#include "heap.h"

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
    // The house cut off by the right edge is as wide as this once mirrored,
    // up to the fence on its other side. The trees after it start in a gap.
    HOUSE_WIDTH = 36,
    TOP_TREE_PERIOD = 32,
    TOP_TREE_GAP = 24,
};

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

static u8 PicturePixel(u16 *tilemap, const u8 *tiles, int x, int y)
{
    // The outermost columns are a dark outline that the frame used to hide.
    x = x < 1 ? 1 : (x > NATIVE_WIDTH - 2 ? NATIVE_WIDTH - 2 : x);
    u16 entry = *MapEntry(tilemap, x / 8, y / 8);

    return tiles[(entry & (MAX_TILES - 1)) * TILE_SIZE + (y % 8) * 8 + x % 8];
}

// Native column that shows at x in the parts drawn dot by dot.
static int SourceColumn(int x)
{
    if (x < 0) {
        return (x + BOTTOM_TREE_PERIOD * 4) % BOTTOM_TREE_PERIOD;
    }

    int beyond = x - NATIVE_WIDTH;

    return beyond < HOUSE_WIDTH ? NATIVE_WIDTH - 1 - beyond : (beyond - HOUSE_WIDTH + TOP_TREE_GAP) % TOP_TREE_PERIOD;
}

static void WidenPicture(BgConfig *bgConfig, int sideCols, enum HeapID heapID)
{
    u16 *tilemap = Bg_GetTilemapBuffer(bgConfig, TV_LAYER_PICTURE);
    u8 *tiles = Heap_Alloc(heapID, MAX_TILES * TILE_SIZE);
    int numTiles = NATIVE_COLS * ROWS;

    memcpy(tiles, Bg_GetCharPtr(TV_LAYER_PICTURE), numTiles * TILE_SIZE);

    for (int y = 0; y < ROWS * 8; y++) {
        for (int x = 0; x < NATIVE_WIDTH; x += NATIVE_WIDTH - 1) {
            u16 entry = *MapEntry(tilemap, x / 8, y / 8);
            tiles[(entry & (MAX_TILES - 1)) * TILE_SIZE + (y % 8) * 8 + x % 8] = PicturePixel(tilemap, tiles, x, y);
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
                    tile[i] = PicturePixel(tilemap, tiles, SourceColumn(col * 8 + i % 8), row * 8 + i / 8);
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
