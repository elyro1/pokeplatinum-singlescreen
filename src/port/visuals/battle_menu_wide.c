#include "port/visuals/battle_menu_wide.h"

#include <simulator/sim.h>
#include <string.h>

#include "battle_sub_menus/battle_bag.h"
#include "battle_sub_menus/battle_party.h"
#include "port/visuals/widescreen.h"

#include "render_view.h"
#include "sys_task_manager.h"

enum {
    COLS = 32,
    ROWS = 24,
    WIDE_COLS = 64,
    BLOCK_ENTRIES = 32 * 32,
    WIDE_ENTRIES = BLOCK_ENTRIES * 2,
    NUM_LAYERS = 4,
    MAX_MOVED_SPRITES = 48,
    CURSOR_CORNERS = 4,
    TILE_MASK = 0x3FF,
    FLIP_H = 1 << 10,
    FLIP_V = 1 << 11,
    SCREEN_BASE_SIZE = 0x800,

    // Each row's cuts add up to this.
    ALL_PARTS = 4,

    // Message boxes on layer 0, by the last column inside their frame.
    BOX_TOP_ROW = 18,
    BOX_SHORT_LAST_COL = 23,
    BOX_LONG_LAST_COL = 28,
    BOX_LONG_FRAME_COL = 30,

    // The pressed card's text; free on layer 1 while the party screen shows.
    CARD_BASE_TILE = 848,
    CARD_MAX_TILES = 176,
};

// Inserts `parts` quarters of the additional columns before native column `col`.
// Backgrounds repeat the column to the left there, and text is left blank.
typedef struct Cut {
    u8 firstRow;
    u8 endRow;
    u8 col;
    u8 parts;
} Cut;

typedef struct Layout {
    const Cut *art; // Panels, buttons and the cursor around them.
    const Cut *text; // Text, and the sprites next to it.
} Layout;

typedef struct ColumnMap {
    u8 parts[ROWS][COLS];
} ColumnMap;

#define END { 0, 0, 0, 0 }

// Prev and next at the left, a button in the middle, Cancel at the right.
#define PREV_NEXT_ART  { 18, 24, 11, 1 }, { 18, 24, 15, 1 }, { 18, 24, 21, 1 }, { 18, 24, 26, 1 }
#define PREV_NEXT_TEXT { 18, 24, 11, 1 }, { 18, 24, 13, 1 }, { 18, 24, 24, 1 }, { 18, 24, 26, 1 }
// One button up to Cancel.
#define CONFIRM_ART  { 19, 24, 6, 2 }, { 19, 24, 20, 2 }
#define CONFIRM_TEXT { 19, 24, 2, 2 }, { 19, 24, 25, 2 }
// Two columns of buttons with centered text.
#define CARDS_ART(first, end)  { first, end, 4, 1 }, { first, end, 12, 1 }, { first, end, 20, 1 }, { first, end, 28, 1 }
#define CARDS_TEXT(first, end) { first, end, 1, 1 }, { first, end, 15, 1 }, { first, end, 17, 1 }, { first, end, 31, 1 }
// The Pokémon's name and types stay at the left.
#define HEADER(end)         { 0, end, 30, 4 }
#define CONTEST_HEADER(end) { 0, end, 23, 4 }
// A move's stats at the left and its description at the right.
#define MOVE_INFO_ART  { 4, 7, 8, 4 }, { 7, 18, 6, 2 }, { 7, 18, 24, 2 }
#define MOVE_INFO_TEXT { 4, 8, 15, 2 }, { 4, 8, 31, 2 }, { 8, 10, 1, 1 }, { 8, 10, 14, 1 }, { 10, 13, 6, 2 }, { 13, 18, 9, 2 }, { 8, 18, 31, 2 }

static const Cut sPartyArt[] = { { 0, 19, 6, 2 }, { 0, 19, 22, 2 }, { 19, 24, 27, 4 }, END };
// Names stay next to the icons; genders and HP move to the right edge. The right
// column's cards are a row lower.
#define NAME_ROWS(slotRow, col) { slotRow, slotRow + 3, col + 14, 2 }
#define HP_ROWS(slotRow, col)   { slotRow + 3, slotRow + 6, col + 6, 2 }
static const Cut sPartyText[] = {
    NAME_ROWS(0, 0), HP_ROWS(0, 0), NAME_ROWS(6, 0), HP_ROWS(6, 0), NAME_ROWS(12, 0), HP_ROWS(12, 0),
    NAME_ROWS(1, 16), HP_ROWS(1, 16), NAME_ROWS(7, 16), HP_ROWS(7, 16), NAME_ROWS(13, 16), { 16, 19, 22, 2 },
    { 0, 1, 22, 2 }, { 18, 19, 6, 2 }, { 19, 24, 26, 4 }, END
};

static const Cut sSelectArt[] = { { 0, 18, 8, 2 }, { 0, 18, 24, 2 }, { 18, 24, 4, 1 }, { 18, 24, 9, 1 }, { 18, 24, 17, 1 }, { 18, 24, 22, 1 }, END };
static const Cut sSelectText[] = { { 0, 18, 8, 2 }, { 0, 18, 24, 2 }, { 18, 24, 2, 1 }, { 18, 24, 12, 1 }, { 18, 24, 14, 1 }, { 18, 24, 25, 1 }, END };

static const Cut sSummaryArt[] = {
    HEADER(4),
    { 4, 6, 20, 2 }, { 6, 9, 7, 2 }, { 9, 18, 18, 2 },
    { 4, 7, 22, 2 }, { 7, 18, 27, 2 },
    PREV_NEXT_ART, END
};
static const Cut sSummaryText[] = {
    HEADER(4),
    { 4, 6, 20, 2 }, { 6, 9, 12, 2 }, { 9, 18, 20, 2 },
    { 4, 6, 23, 2 }, { 6, 7, 22, 2 }, { 7, 18, 27, 2 },
    PREV_NEXT_TEXT, END
};

static const Cut sMovesArt[] = { HEADER(5), CARDS_ART(5, 18), PREV_NEXT_ART, END };
static const Cut sMovesText[] = { HEADER(5), CARDS_TEXT(5, 18), PREV_NEXT_TEXT, END };

static const Cut sMoveSummaryArt[] = { HEADER(4), MOVE_INFO_ART, { 18, 24, 10, 2 }, { 18, 24, 24, 2 }, END };
static const Cut sMoveSummaryText[] = { HEADER(4), MOVE_INFO_TEXT, { 18, 24, 10, 2 }, { 18, 24, 24, 2 }, END };

static const Cut sRestorePPArt[] = { HEADER(5), CARDS_ART(5, 18), { 18, 24, 27, 4 }, END };
static const Cut sRestorePPText[] = { HEADER(5), CARDS_TEXT(5, 18), { 18, 24, 26, 4 }, END };

static const Cut sLearnMoveArt[] = {
    CONTEST_HEADER(6), CARDS_ART(6, 18),
    { 18, 24, 8, 1 }, { 18, 24, 12, 1 }, { 18, 24, 20, 1 }, { 18, 24, 25, 1 }, END
};
static const Cut sLearnMoveText[] = {
    CONTEST_HEADER(5), CARDS_TEXT(5, 18),
    { 18, 24, 8, 1 }, { 18, 24, 9, 1 }, { 18, 24, 23, 1 }, { 18, 24, 25, 1 }, END
};

// The description's bottom edge is a row lower here.
static const Cut sConfirmArt[] = { CONTEST_HEADER(4), MOVE_INFO_ART, { 18, 19, 6, 2 }, { 18, 19, 24, 2 }, CONFIRM_ART, END };
static const Cut sConfirmText[] = { CONTEST_HEADER(4), MOVE_INFO_TEXT, CONFIRM_TEXT, END };

// The appeal panel reaches up to the description, so only the description widens.
static const Cut sConfirmContestArt[] = { CONTEST_HEADER(6), { 6, 19, 24, 4 }, CONFIRM_ART, END };
static const Cut sConfirmContestText[] = { CONTEST_HEADER(5), { 5, 10, 15, 2 }, { 5, 10, 31, 2 }, { 10, 18, 31, 4 }, CONFIRM_TEXT, END };

static const Cut sBagMenuArt[] = { CARDS_ART(0, 19), CONFIRM_ART, END };
static const Cut sBagMenuText[] = { { 0, 19, 2, 1 }, { 0, 19, 14, 1 }, { 0, 19, 18, 1 }, { 0, 19, 30, 1 }, CONFIRM_TEXT, END };

static const Cut sPocketArt[] = { CARDS_ART(0, 19), { 19, 24, 11, 2 }, { 19, 24, 26, 2 }, END };
static const Cut sPocketText[] = { CARDS_TEXT(0, 19), { 19, 24, 11, 2 }, { 19, 24, 26, 2 }, END };

static const Cut sUseItemArt[] = { { 0, 18, 16, 4 }, CONFIRM_ART, END };
static const Cut sUseItemText[] = { { 0, 8, 19, 4 }, { 8, 18, 31, 4 }, CONFIRM_TEXT, END };

static const Layout sPartyLayouts[] = {
    [BATTLE_PARTY_SCREEN_POKEMON_PARTY] = { sPartyArt, sPartyText },
    [BATTLE_PARTY_SCREEN_SELECT_POKEMON] = { sSelectArt, sSelectText },
    [BATTLE_PARTY_SCREEN_POKEMON_SUMMARY] = { sSummaryArt, sSummaryText },
    [BATTLE_PARTY_SCREEN_POKEMON_MOVES] = { sMovesArt, sMovesText },
    [BATTLE_PARTY_SCREEN_MOVE_SUMMARY] = { sMoveSummaryArt, sMoveSummaryText },
    [BATTLE_PARTY_SCREEN_RESTORE_MOVE_PP] = { sRestorePPArt, sRestorePPText },
    [BATTLE_PARTY_SCREEN_LEARN_MOVE] = { sLearnMoveArt, sLearnMoveText },
    [BATTLE_PARTY_SCREEN_CONFIRM_LEARN_MOVE] = { sConfirmArt, sConfirmText },
    [BATTLE_PARTY_SCREEN_LEARN_MOVE_CONTEST_STATS] = { sLearnMoveArt, sLearnMoveText },
    [BATTLE_PARTY_SCREEN_CONFIRM_LEARN_MOVE_CONTEST_STATS] = { sConfirmContestArt, sConfirmContestText },
};

static const Layout sBagLayouts[] = {
    [BATTLE_BAG_SCREEN_MENU] = { sBagMenuArt, sBagMenuText },
    [BATTLE_BAG_SCREEN_POCKET_MENU] = { sPocketArt, sPocketText },
    [BATTLE_BAG_SCREEN_USE_ITEM] = { sUseItemArt, sUseItemText },
};

// VRAM that each menu leaves free, for four 64x32 screens.
static const u32 sScreenBases[] = {
    [BATTLE_MENU_WIDE_PARTY] = 0x2000,
    [BATTLE_MENU_WIDE_BAG] = 0x8000,
};

static BgConfig *sBgConfig = NULL; // NULL while the menus are native.
static enum BattleMenuWideKind sKind;
static int sScreen;
static SysTask *sTask;
static int sExtraCols;
static u16 sWideScreens[NUM_LAYERS][WIDE_ENTRIES];
static BOOL sHasWideScreens;
static const Window *sPressedCard; // NULL unless it is moved.
static int sPressedCardUp;
static ColumnMap sArtMap;
static ColumnMap sTextMap;

static void AddCut(ColumnMap *map, int firstRow, int endRow, int cutCol, int parts)
{
    for (int row = firstRow; row < endRow; row++) {
        for (int col = cutCol; col < COLS; col++) {
            map->parts[row][col] += parts;
        }
    }
}

static void BuildMap(ColumnMap *map, const Cut *cuts)
{
    memset(map, 0, sizeof(*map));

    for (; cuts->parts != 0; cuts++) {
        AddCut(map, cuts->firstRow, cuts->endRow, cuts->col, cuts->parts);
    }
}

static void BuildMaps(void)
{
    const Layout *layout = sKind == BATTLE_MENU_WIDE_PARTY ? &sPartyLayouts[sScreen] : &sBagLayouts[sScreen];

    BuildMap(&sArtMap, layout->art);
    BuildMap(&sTextMap, layout->text);
}

static int ColumnShift(int parts)
{
    return parts * sExtraCols / ALL_PARTS;
}

static u16 *WideEntry(u16 *wide, int col, int row)
{
    col &= WIDE_COLS - 1;
    return &wide[(col / 32) * BLOCK_ENTRIES + row * 32 + col % 32];
}

static u16 NativeEntry(int layer, int col, int row)
{
    const u16 *tilemap = Bg_GetTilemapBuffer(sBgConfig, layer);

    // The Bag's art layer is 512x512 dots and scrolls to the current screen.
    if (sKind == BATTLE_MENU_WIDE_BAG && layer == BG_LAYER_MAIN_2) {
        col = (col + Bg_GetXOffset(sBgConfig, layer) / 8) & 63;
        row = (row + Bg_GetYOffset(sBgConfig, layer) / 8) & 63;
        tilemap += (row / 32 * 2 + col / 32) * BLOCK_ENTRIES;
    }

    return tilemap[row % 32 * 32 + col % 32];
}

static u16 PixelColor(const u8 *tiles, u16 entry, int x, int y)
{
    x = (entry & FLIP_H) ? 7 - x : x;
    y = (entry & FLIP_V) ? 7 - y : y;

    u8 pair = tiles[(entry & TILE_MASK) * TILE_SIZE_4BPP + y * 4 + x / 2];
    int color = (x & 1) ? pair >> 4 : pair & 0xF;

    return ((const u16 *)HW_BG_PLTT)[color == 0 ? 0 : (entry >> 12) * 16 + color];
}

// Whether every column of a tile looks like the view's native edge.
static BOOL ContinuesEdge(const u8 *tiles, u16 entry, u16 edge)
{
    for (int y = 0; y < 8; y++) {
        u16 color = PixelColor(tiles, edge, 0, y);

        for (int x = 0; x < 8; x++) {
            if (PixelColor(tiles, entry, x, y) != color) {
                return FALSE;
            }
        }
    }
    return TRUE;
}

// The few dots beside the outermost columns: panels start within those, so they can't
// just be repeated. Takes a plain tile from elsewhere on the screen.
static u16 MarginEntry(int layer, const u8 *tiles, int row)
{
    u16 edge = NativeEntry(layer, 0, row);

    for (int i = 0; i < ROWS; i++) {
        for (int col = 0; col < COLS; col++) {
            u16 entry = NativeEntry(layer, col, (row + i) % ROWS);

            if (ContinuesEdge(tiles, entry, edge)) {
                return entry;
            }
        }
    }
    return edge ^ FLIP_H;
}

static BOOL HasLayer(int layer)
{
    return layer != BG_LAYER_MAIN_3 || sKind == BATTLE_MENU_WIDE_PARTY;
}

static int BoxLastColumn(int layer, int row)
{
    if (layer != BG_LAYER_MAIN_0 || row < BOX_TOP_ROW) {
        return 0;
    }

    if (NativeEntry(layer, BOX_LONG_FRAME_COL, row) != 0) {
        return BOX_LONG_LAST_COL;
    }

    BOOL hasShortBox = sKind == BATTLE_MENU_WIDE_PARTY && (sScreen == BATTLE_PARTY_SCREEN_POKEMON_PARTY || sScreen == BATTLE_PARTY_SCREEN_RESTORE_MOVE_PP);
    return hasShortBox ? BOX_SHORT_LAST_COL : 0;
}

static void WidenLayer(int layer, u16 *wide)
{
    BOOL isArt = layer >= BG_LAYER_MAIN_2;
    // The party's buttons are on a layer of their own over the backdrop.
    BOOL hasMargin = layer == BG_LAYER_MAIN_3 || (sKind == BATTLE_MENU_WIDE_BAG && layer == BG_LAYER_MAIN_2);
    const ColumnMap *map = isArt ? &sArtMap : &sTextMap;
    const u8 *tiles = Bg_GetCharPtr(layer);

    memset(wide, 0, WIDE_ENTRIES * sizeof(u16));

    for (int row = 0; row < ROWS; row++) {
        int boxLastCol = BoxLastColumn(layer, row);
        int next = 0;
        u16 previous = 0;

        for (int col = 0; col < COLS; col++) {
            u16 entry = NativeEntry(layer, col, row);
            int parts = boxLastCol ? (col > boxLastCol ? ALL_PARTS : 0) : map->parts[row][col];
            int wideCol = col + ColumnShift(parts);

            for (; next < wideCol; next++) {
                *WideEntry(wide, next, row) = isArt || boxLastCol ? previous : 0;
            }
            *WideEntry(wide, next++, row) = entry;
            previous = entry;
        }

        if (hasMargin) {
            u16 margin = MarginEntry(layer, tiles, row);

            for (int col = next; col < WIDE_COLS; col++) {
                *WideEntry(wide, col, row) = margin;
            }
        }
    }
}

// Name and HP rows widen differently, so a card's text can't scroll within its window:
// draws the text again, moved up with the card, on tiles of its own.
static void DrawPressedCard(u16 *wide)
{
    static u8 sTiles[CARD_MAX_TILES * TILE_SIZE_4BPP];

    const Window *window = sPressedCard;
    const u8 *pixels = window->pixels;
    int left = window->tilemapLeft;
    int firstCol = left + ColumnShift(sTextMap.parts[window->tilemapTop][left]);
    int lastCol = left + window->width - 1;
    int width = lastCol + ColumnShift(sTextMap.parts[window->tilemapTop][lastCol]) - firstCol + 1;

    GF_ASSERT(width * window->height <= CARD_MAX_TILES);
    memset(sTiles, 0, sizeof(sTiles));

    for (int y = sPressedCardUp; y < window->height * 8; y++) {
        const u8 *parts = sTextMap.parts[window->tilemapTop + y / 8];
        int wideY = y - sPressedCardUp;

        for (int x = 0; x < window->width * 8; x++) {
            u8 pair = pixels[(y / 8 * window->width + x / 8) * TILE_SIZE_4BPP + y % 8 * 4 + x % 8 / 2];
            int color = (x & 1) ? pair >> 4 : pair & 0xF;

            if (color != 0) {
                int col = left + x / 8;
                int wideCol = col + ColumnShift(parts[col]) - firstCol;

                sTiles[(wideY / 8 * width + wideCol) * TILE_SIZE_4BPP + wideY % 8 * 4 + x % 8 / 2] |= color << ((x & 1) * 4);
            }
        }
    }

    memcpy((u8 *)Bg_GetCharPtr(window->bgLayer) + CARD_BASE_TILE * TILE_SIZE_4BPP, sTiles, width * window->height * TILE_SIZE_4BPP);

    for (int row = 0; row < window->height; row++) {
        for (int col = 0; col < width; col++) {
            *WideEntry(wide, firstCol + col, window->tilemapTop + row) = (window->palette << 12) | (CARD_BASE_TILE + row * width + col);
        }
    }
}

static void ShowWideScreen(int layer, u32 screenBase, int xOffset)
{
    REGType16v *controls[NUM_LAYERS] = { &reg_G2_BG0CNT, &reg_G2_BG1CNT, &reg_G2_BG2CNT, &reg_G2_BG3CNT };
    REGType16v *control = controls[layer];

    *control = (*control & ~(REG_G2_BG0CNT_SCREENSIZE_MASK | REG_G2_BG0CNT_SCREENBASE_MASK))
        | (GX_BG_SCRSIZE_TEXT_512x256 << REG_G2_BG0CNT_SCREENSIZE_SHIFT)
        | ((screenBase / SCREEN_BASE_SIZE) << REG_G2_BG0CNT_SCREENBASE_SHIFT);

    switch (layer) {
    case BG_LAYER_MAIN_0:
        G2_SetBG0Offset(xOffset, 0);
        break;
    case BG_LAYER_MAIN_1:
        G2_SetBG1Offset(xOffset, 0);
        break;
    case BG_LAYER_MAIN_2:
        G2_SetBG2Offset(xOffset, 0);
        break;
    case BG_LAYER_MAIN_3:
        G2_SetBG3Offset(xOffset, 0);
        break;
    }
}

static u8 *WideScreenVRAM(int layer)
{
    return (u8 *)HW_BG_VRAM + sScreenBases[sKind] + layer * sizeof(sWideScreens[layer]);
}

static void UploadLayer(int layer)
{
    WidenLayer(layer, sWideScreens[layer]);
    if (sPressedCard != NULL && sPressedCard->bgLayer == layer) {
        DrawPressedCard(sWideScreens[layer]);
    }
    memcpy(WideScreenVRAM(layer), sWideScreens[layer], sizeof(sWideScreens[layer]));
}

// Copying a window immediately also copies its layer's native screen to wherever the layer
// displays from. Only widens those layers again: the others' changes have to wait for
// VBlank, when the sprites that go with them arrive.
static void Task_RestoreScreens(SysTask *task, void *data)
{
    if (!sHasWideScreens) {
        return;
    }

    for (int layer = 0; layer < NUM_LAYERS; layer++) {
        if (HasLayer(layer) && memcmp(WideScreenVRAM(layer), sWideScreens[layer], sizeof(sWideScreens[layer])) != 0) {
            UploadLayer(layer);
        }
    }
}

void BattleMenuWide_Begin(BgConfig *bgConfig, enum BattleMenuWideKind kind)
{
    if (!Widescreen_IsSingleScreen() || !Widescreen_BattleMenusEnabled()) {
        return;
    }

    sBgConfig = bgConfig;
    sKind = kind;
    sScreen = 0;
    sHasWideScreens = FALSE;
    sPressedCard = NULL;
    BuildMaps();
    // Last, after the text printers.
    sTask = SysTask_CreateOnPrintQueue(Task_RestoreScreens, NULL, 0xFFFFFFFF);
}

void BattleMenuWide_End(void)
{
    if (sBgConfig != NULL) {
        SysTask_Done(sTask);
        sBgConfig = NULL;
        RenderView_SetHorizontalMargin(0);
        SIM_SetWideUI(FALSE);
    }
}

void BattleMenuWide_SetScreen(int screen)
{
    if (sBgConfig != NULL && sScreen != screen) {
        sScreen = screen;
        sPressedCard = NULL;
        BuildMaps();
    }
}

void BattleMenuWide_SetPressedCard(const Window *window, int up)
{
    sPressedCard = up != 0 ? window : NULL;
    sPressedCardUp = up;
}

BOOL BattleMenuWide_IsActive(void)
{
    return sBgConfig != NULL;
}

void BattleMenuWide_Update(void)
{
    if (sBgConfig == NULL) {
        return;
    }

    // The window can be resized at any time.
    int margins = (int)SIM_SetWideUI(TRUE) - COLS * 8;

    sExtraCols = margins / 8;
    RenderView_SetHorizontalMargin(margins / 2);

    for (int layer = 0; layer < NUM_LAYERS; layer++) {
        if (HasLayer(layer)) {
            UploadLayer(layer);
            ShowWideScreen(layer, sScreenBases[sKind] + layer * sizeof(sWideScreens[layer]), sExtraCols * 4);
        }
    }

    sHasWideScreens = TRUE;
}

static int SpriteX(const ColumnMap *map, int x, int y)
{
    int col = x < 0 ? 0 : x / 8;
    int row = y < 0 ? 0 : y / 8 % ROWS;

    return x + ColumnShift(map->parts[row][col < COLS ? col : COLS - 1]) * 8 - sExtraCols * 4;
}

void BattleMenuWide_DrawSprites(SpriteManager *spriteMan, ManagedSprite *const *sprites, int count, CursorRenderer *cursor, ManagedSprite *indicator)
{
    ManagedSprite *moved[MAX_MOVED_SPRITES];
    s16 nativeX[MAX_MOVED_SPRITES], y[MAX_MOVED_SPRITES];
    int numMoved = 0;

    if (sBgConfig == NULL) {
        SpriteSystem_DrawSprites(spriteMan);
        return;
    }

    GF_ASSERT(count + CURSOR_CORNERS + 1 <= MAX_MOVED_SPRITES);

    for (int i = 0; i < count; i++) {
        moved[numMoved++] = sprites[i];
    }
    for (int i = 0; i < CURSOR_CORNERS; i++) {
        moved[numMoved++] = cursor->sprites[i];
    }
    if (indicator != NULL) {
        moved[numMoved++] = indicator;
    }

    for (int i = 0; i < numMoved; i++) {
        ManagedSprite_GetPositionXY(moved[i], &nativeX[i], &y[i]);
        ManagedSprite_SetPositionXY(moved[i], SpriteX(i < count ? &sTextMap : &sArtMap, nativeX[i], y[i]), y[i]);
    }

    SpriteSystem_DrawSprites(spriteMan);

    for (int i = 0; i < numMoved; i++) {
        ManagedSprite_SetPositionXY(moved[i], nativeX[i], y[i]);
    }
}
