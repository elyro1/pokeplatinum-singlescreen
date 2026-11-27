// New-game run setup: the gameplay rules and Nuzlocke mode for the new save, between New Game
// and Rowan's intro. Laid out like the Options menu so it works with a controller.
#include "port/gameplay/run_setup.h"

#include <nitro.h>
#include <simulator/sim.h>
#include <string.h>

#include "constants/heap.h"
#include "constants/narc.h"
#include "generated/text_banks.h"

#include "main_menu/application_template.h"
#include "port/gameplay/run_config.h"

#include "bg_window.h"
#include "font.h"
#include "game_start.h"
#include "graphics.h"
#include "gx_layers.h"
#include "heap.h"
#include "main.h"
#include "message.h"
#include "narc.h"
#include "overlay_manager.h"
#include "port/debug/autoplay_test.h"
#include "render_window.h"
#include "screen_fade.h"
#include "sound_playback.h"
#include "string_gf.h"
#include "system.h"
#include "text.h"
#include "vram_transfer.h"

#include "res/graphics/options_menu/config_gra.naix"
#include "res/text/bank/nuzlocke.h"

FS_EXTERN_OVERLAY(game_start);
FS_EXTERN_OVERLAY(main_menu);

#define ENTRIES_BASE_TILE         10
#define ENTRIES_WIDTH             30
#define ENTRIES_HEIGHT            16
#define DESCRIPTION_BASE_TILE     (ENTRIES_BASE_TILE + ENTRIES_WIDTH * ENTRIES_HEIGHT)
#define DESCRIPTION_WIDTH         27
#define DESCRIPTION_HEIGHT        4
#define STANDARD_WINDOW_BASE_TILE (DESCRIPTION_BASE_TILE + DESCRIPTION_WIDTH * DESCRIPTION_HEIGHT)
#define MESSAGE_BOX_BASE_TILE     (STANDARD_WINDOW_BASE_TILE + 9)

#define ROW_HEIGHT       16
#define FIRST_ROW_OFFSET 8 // The entries window starts one tile down
#define VALUE_X          112

#define HEAP_SIZE 0x10000

typedef struct {
    u16 label;
    u16 description;
    u8 valueCount; // 0: no value (Start)
    u16 values[EXP_CAP_COUNT]; // The level cap has the most
} RowInfo;

static const RowInfo sRows[ROW_COUNT] = {
    [ROW_RULES] = { RunSetup_Text_Rules, RunSetup_Text_RulesDescription, RULES_COUNT, { RunSetup_Text_RulesSingleScreen, RunSetup_Text_RulesClassic } },
    [ROW_WILD] = { RunSetup_Text_Wild, RunSetup_Text_WildDescription, 2, { RunSetup_Text_Normal, RunSetup_Text_Randomized } },
    [ROW_STARTERS] = { RunSetup_Text_Starters, RunSetup_Text_StartersDescription, 2, { RunSetup_Text_Normal, RunSetup_Text_Randomized } },
    [ROW_GYM_LEADERS] = { RunSetup_Text_GymLeaders, RunSetup_Text_GymLeadersDescription, 2, { RunSetup_Text_Normal, RunSetup_Text_Shuffled } },
    [ROW_TRAINERS] = { RunSetup_Text_Trainers, RunSetup_Text_TrainersDescription, 2, { RunSetup_Text_Normal, RunSetup_Text_Randomized } },
    [ROW_LEVEL_CAP] = { RunSetup_Text_LevelCap, RunSetup_Text_LevelCapDescription, EXP_CAP_COUNT, { RunSetup_Text_CapNone, RunSetup_Text_CapHard, RunSetup_Text_CapSoft } },
    [ROW_MODE] = { RunSetup_Text_Mode, RunSetup_Text_ModeDescription, 2, { RunSetup_Text_Normal, RunSetup_Text_Nuzlocke } },
    [ROW_DUPES] = { RunSetup_Text_Dupes, RunSetup_Text_DupesDescription, 2, { RunSetup_Text_On, RunSetup_Text_Off } },
    [ROW_START] = { RunSetup_Text_Start, RunSetup_Text_StartDescription, 0, { 0 } },
};

enum RunSetupState {
    STATE_SETUP,
    STATE_FADE_IN,
    STATE_INPUT,
    STATE_FADE_OUT,
    STATE_TEARDOWN,
};

typedef struct {
    BgConfig *bgConfig;
    MessageLoader *loader;
    Window entries;
    Window description;
    void *tilemapBuffer;
    NNSG2dScreenData *tilemap;
    u8 values[ROW_COUNT];
    u8 visible[ROW_COUNT];
    u8 visibleCount;
    u8 cursor; // Index into visible
    BOOL start;
} RunSetup;

static void RunSetup_VBlank(void *data)
{
    RunSetup *setup = data;
    VramTransfer_Process();
    Bg_RunScheduledUpdates(setup->bgConfig);
    OS_SetIrqCheckFlag(OS_IE_V_BLANK);
}

static void RunSetup_UpdateVisibleRows(RunSetup *setup)
{
    setup->visibleCount = 0;
    for (u8 row = 0; row < ROW_COUNT; row++) {
        // The dupes clause only matters for a Nuzlocke.
        if (row == ROW_DUPES && setup->values[ROW_MODE] == 0) {
            continue;
        }
        setup->visible[setup->visibleCount++] = row;
    }
}

static void RunSetup_PrintDescription(RunSetup *setup)
{
    Window_FillTilemap(&setup->description, PIXEL_FILL(15));
    String *string = MessageLoader_GetNewString(setup->loader, sRows[setup->visible[setup->cursor]].description);
    Text_AddPrinterWithParamsAndColor(&setup->description, FONT_MESSAGE, string, 4, 0, TEXT_SPEED_NO_TRANSFER, TEXT_COLOR(1, 2, 15), NULL);
    String_Free(string);
    Window_ScheduleCopyToVRAM(&setup->description);
}

static void RunSetup_PrintEntries(RunSetup *setup)
{
    Window_FillTilemap(&setup->entries, PIXEL_FILL(15));
    for (u8 i = 0; i < setup->visibleCount; i++) {
        const RowInfo *row = &sRows[setup->visible[i]];
        String *string = MessageLoader_GetNewString(setup->loader, row->label);
        Text_AddPrinterWithParamsAndColor(&setup->entries, FONT_SYSTEM, string, 4, i * ROW_HEIGHT, TEXT_SPEED_NO_TRANSFER, TEXT_COLOR(1, 2, 15), NULL);
        String_Free(string);
        if (row->valueCount != 0) {
            string = MessageLoader_GetNewString(setup->loader, row->values[setup->values[setup->visible[i]]]);
            Text_AddPrinterWithParamsAndColor(&setup->entries, FONT_SYSTEM, string, VALUE_X, i * ROW_HEIGHT, TEXT_SPEED_NO_TRANSFER, TEXT_COLOR(3, 4, 15), NULL);
            String_Free(string);
        }
    }
    Window_ScheduleCopyToVRAM(&setup->entries);
}

static void RunSetup_MoveCursorBar(RunSetup *setup, BOOL scheduled)
{
    int y = -(setup->cursor * ROW_HEIGHT + FIRST_ROW_OFFSET);
    if (scheduled) {
        Bg_ScheduleScroll(setup->bgConfig, BG_LAYER_MAIN_0, BG_OFFSET_UPDATE_SET_Y, y);
    } else {
        Bg_SetOffset(setup->bgConfig, BG_LAYER_MAIN_0, BG_OFFSET_UPDATE_SET_Y, y);
    }
}

static void RunSetup_InitValues(RunSetup *setup)
{
    // The rows have their own settings, so a ROM hack's code defaults show up there.
    GameplayConfig defaults;
    GameplayConfig_LoadDefaults(&defaults);
    setup->values[ROW_RULES] = RULES_SINGLE_SCREEN;
    setup->values[ROW_WILD] = defaults.randomizedWildEncounters ? 1 : 0;
    setup->values[ROW_STARTERS] = defaults.randomizedStarters ? 1 : 0;
    setup->values[ROW_GYM_LEADERS] = defaults.shuffledGymLeaders ? 1 : 0;
    setup->values[ROW_TRAINERS] = defaults.randomizedTrainers ? 1 : 0;
    setup->values[ROW_LEVEL_CAP] = defaults.expCap < EXP_CAP_COUNT ? defaults.expCap : EXP_CAP_NONE;
    setup->values[ROW_MODE] = 0;
    setup->values[ROW_DUPES] = 0; // On
}

static void RunSetup_SetupGraphics(RunSetup *setup)
{
    SetVBlankCallback(NULL, NULL);
    DisableHBlank();
    GXLayers_DisableEngineALayers();
    GXLayers_DisableEngineBLayers();
    GX_SetVisiblePlane(0);
    GXS_SetVisiblePlane(0);

    GXBanks banks = {
        GX_VRAM_BG_128_A,
        GX_VRAM_BGEXTPLTT_NONE,
        GX_VRAM_SUB_BG_128_C,
        GX_VRAM_SUB_BGEXTPLTT_NONE,
        GX_VRAM_OBJ_16_G,
        GX_VRAM_OBJEXTPLTT_NONE,
        GX_VRAM_SUB_OBJ_16_I,
        GX_VRAM_SUB_OBJEXTPLTT_NONE,
        GX_VRAM_TEX_NONE,
        GX_VRAM_TEXPLTT_NONE,
    };
    GXLayers_SetBanks(&banks);
    ResetVisibleHardwareWindows(DS_SCREEN_MAIN);
    ResetVisibleHardwareWindows(DS_SCREEN_SUB);

    setup->bgConfig = BgConfig_New(HEAP_ID_OPTIONS_MENU);
    GraphicsModes modes = { GX_DISPMODE_GRAPHICS, GX_BGMODE_0, GX_BGMODE_0, GX_BG0_AS_2D };
    SetAllGraphicsModes(&modes);

    // BG0: cursor bar, BG1: windows, BG2: backdrop, as in the Options menu.
    static const u8 sLayers[] = { BG_LAYER_MAIN_0, BG_LAYER_MAIN_1, BG_LAYER_MAIN_2, BG_LAYER_SUB_0 };
    static const u8 sScreenBases[] = { GX_BG_SCRBASE_0xf800, GX_BG_SCRBASE_0xf000, GX_BG_SCRBASE_0xe800, GX_BG_SCRBASE_0xf800 };
    static const u8 sPriorities[] = { 1, 2, 3, 0 };
    for (int i = 0; i < (int)NELEMS(sLayers); i++) {
        BgTemplate template = {
            .x = 0,
            .y = 0,
            .bufferSize = 0x800,
            .baseTile = 0,
            .screenSize = BG_SCREEN_SIZE_256x256,
            .colorMode = GX_BG_COLORMODE_16,
            .screenBase = sScreenBases[i],
            .charBase = GX_BG_CHARBASE_0x00000,
            .bgExtPltt = GX_BG_EXTPLTT_01,
            .priority = sPriorities[i],
            .areaOver = 0,
            .mosaic = FALSE,
        };
        Bg_InitFromTemplate(setup->bgConfig, sLayers[i], &template, BG_TYPE_STATIC);
        Bg_ClearTilemap(setup->bgConfig, sLayers[i]);
    }
    Bg_ClearTilesRange(BG_LAYER_MAIN_0, 32, 0, HEAP_ID_OPTIONS_MENU);
    Bg_ClearTilesRange(BG_LAYER_SUB_0, 32, 0, HEAP_ID_OPTIONS_MENU);

    // The Options menu's cursor bar and backdrop tiles.
    NARC *narc = NARC_ctor(NARC_INDEX_GRAPHIC__CONFIG_GRA, HEAP_ID_OPTIONS_MENU);
    NNSG2dCharacterData *tiles;
    void *buffer = Heap_AllocAtEnd(HEAP_ID_OPTIONS_MENU, NARC_GetMemberSize(narc, tiles_NCGR));
    NARC_ReadWholeMember(narc, tiles_NCGR, buffer);
    NNS_G2dGetUnpackedCharacterData(buffer, &tiles);
    Bg_LoadTiles(setup->bgConfig, BG_LAYER_MAIN_0, tiles->pRawData, tiles->szByte, 0);
    Bg_LoadTiles(setup->bgConfig, BG_LAYER_SUB_0, tiles->pRawData, tiles->szByte, 0);
    Heap_Free(buffer);

    NNSG2dPaletteData *palette;
    buffer = Heap_AllocAtEnd(HEAP_ID_OPTIONS_MENU, NARC_GetMemberSize(narc, tiles_NCLR));
    NARC_ReadWholeMember(narc, tiles_NCLR, buffer);
    NNS_G2dGetUnpackedPaletteData(buffer, &palette);
    Bg_LoadPalette(BG_LAYER_MAIN_0, palette->pRawData, PALETTE_SIZE_BYTES, 0);
    Bg_LoadPalette(BG_LAYER_SUB_0, palette->pRawData, PALETTE_SIZE_BYTES, 0);
    Heap_Free(buffer);

    setup->tilemapBuffer = Heap_Alloc(HEAP_ID_OPTIONS_MENU, NARC_GetMemberSize(narc, tilemap_bin));
    NARC_ReadWholeMember(narc, tilemap_bin, setup->tilemapBuffer);
    NNS_G2dGetUnpackedScreenData(setup->tilemapBuffer, &setup->tilemap);
    NARC_dtor(narc);

    SIM_SetMenuBackground(FALSE, GX_PLANEMASK_BG2, SIM_MENU_BACKGROUND_EXTEND_EDGES);
    Bg_FillTilemapRect(setup->bgConfig, BG_LAYER_MAIN_2, 1, 0, 0, 32, 32, TILEMAP_FILL_VAL_INCLUDES_PALETTE);
    Bg_FillTilemapRect(setup->bgConfig, BG_LAYER_SUB_0, 1, 0, 0, 32, 32, TILEMAP_FILL_VAL_INCLUDES_PALETTE);
    Bg_CopyRectToTilemapRect(setup->bgConfig, BG_LAYER_MAIN_0, 0, 0, 32, 2, setup->tilemap->rawData, 0, 0,
        setup->tilemap->screenWidth / 8, setup->tilemap->screenHeight / 8);
    Bg_ScheduleTilemapTransfer(setup->bgConfig, BG_LAYER_MAIN_2);
    Bg_ScheduleTilemapTransfer(setup->bgConfig, BG_LAYER_MAIN_0);
    Bg_ScheduleTilemapTransfer(setup->bgConfig, BG_LAYER_SUB_0);

    Window_Add(setup->bgConfig, &setup->entries, BG_LAYER_MAIN_1, 1, 1, ENTRIES_WIDTH, ENTRIES_HEIGHT, 13, ENTRIES_BASE_TILE);
    Window_Add(setup->bgConfig, &setup->description, BG_LAYER_MAIN_1, 2, 19, DESCRIPTION_WIDTH, DESCRIPTION_HEIGHT, 12, DESCRIPTION_BASE_TILE);
    LoadStandardWindowGraphics(setup->bgConfig, BG_LAYER_MAIN_1, STANDARD_WINDOW_BASE_TILE, 14, STANDARD_WINDOW_SYSTEM, HEAP_ID_OPTIONS_MENU);
    LoadMessageBoxGraphics(setup->bgConfig, BG_LAYER_MAIN_1, MESSAGE_BOX_BASE_TILE, 15, 0, HEAP_ID_OPTIONS_MENU);
    Font_LoadTextPalette(PAL_LOAD_MAIN_BG, PLTT_OFFSET(13), HEAP_ID_OPTIONS_MENU);
    Font_LoadScreenIndicatorsPalette(PAL_LOAD_MAIN_BG, PLTT_OFFSET(12), HEAP_ID_OPTIONS_MENU);
    Window_DrawStandardFrame(&setup->entries, TRUE, STANDARD_WINDOW_BASE_TILE, 14);
    Window_DrawMessageBoxWithScrollCursor(&setup->description, TRUE, MESSAGE_BOX_BASE_TILE, 15);

    setup->loader = MessageLoader_Init(MSG_LOADER_LOAD_ON_DEMAND, NARC_INDEX_MSGDATA__PL_MSG, TEXT_BANK_NUZLOCKE, HEAP_ID_OPTIONS_MENU);
    RunSetup_UpdateVisibleRows(setup);
    RunSetup_PrintEntries(setup);
    RunSetup_PrintDescription(setup);
    RunSetup_MoveCursorBar(setup, FALSE);

    VramTransfer_New(32, HEAP_ID_OPTIONS_MENU);
    SetVBlankCallback(RunSetup_VBlank, setup);
}

static void RunSetup_TeardownGraphics(RunSetup *setup)
{
    SetVBlankCallback(NULL, NULL);
    VramTransfer_Free();
    MessageLoader_Free(setup->loader);
    Window_Remove(&setup->entries);
    Window_Remove(&setup->description);
    Heap_Free(setup->tilemapBuffer);
    Bg_FreeTilemapBuffer(setup->bgConfig, BG_LAYER_SUB_0);
    Bg_FreeTilemapBuffer(setup->bgConfig, BG_LAYER_MAIN_2);
    Bg_FreeTilemapBuffer(setup->bgConfig, BG_LAYER_MAIN_1);
    Bg_FreeTilemapBuffer(setup->bgConfig, BG_LAYER_MAIN_0);
    Heap_Free(setup->bgConfig);
    GXLayers_DisableEngineALayers();
    GXLayers_DisableEngineBLayers();
    GX_SetVisiblePlane(0);
    GXS_SetVisiblePlane(0);
}

// Two bits per row, for the autoplay test bridge.
static inline int RunSetup_PackValues(const RunSetup *setup)
{
    int packed = 0;
    for (u8 row = 0; row < ROW_START; row++) {
        packed |= setup->values[row] << (row * 2);
    }
    return packed;
}

// FALSE when the screen is done.
static BOOL RunSetup_HandleInput(RunSetup *setup)
{
    u8 row = setup->visible[setup->cursor];
    const RowInfo *info = &sRows[row];

    if (JOY_NEW(PAD_BUTTON_B)) {
        Sound_PlayEffect(SE_CONFIRM_sseq_3);
        setup->start = FALSE;
        return FALSE;
    }
    if (JOY_NEW(PAD_BUTTON_START) || (JOY_NEW(PAD_BUTTON_A) && row == ROW_START)) {
        Sound_PlayEffect(SE_CONFIRM_sseq_3);
        setup->start = TRUE;
        return FALSE;
    }

    int step = 0;
    if (JOY_NEW(PAD_KEY_RIGHT) || JOY_NEW(PAD_BUTTON_A)) {
        step = 1;
    } else if (JOY_NEW(PAD_KEY_LEFT)) {
        step = -1;
    }
    if (step != 0 && info->valueCount != 0) {
        setup->values[row] = (setup->values[row] + info->valueCount + step) % info->valueCount;
        if (row == ROW_MODE) {
            RunSetup_UpdateVisibleRows(setup);
        }
        RunSetup_PrintEntries(setup);
        Sound_PlayEffect(SE_CONFIRM_sseq_3);
    }

    int move = JOY_NEW(PAD_KEY_DOWN) ? 1 : JOY_NEW(PAD_KEY_UP) ? -1 : 0;
    if (move != 0) {
        setup->cursor = (setup->cursor + setup->visibleCount + move) % setup->visibleCount;
        RunSetup_MoveCursorBar(setup, TRUE);
        RunSetup_PrintDescription(setup);
        Sound_PlayEffect(SE_CONFIRM_sseq_3);
    }
    return TRUE;
}

static BOOL RunSetup_Init(ApplicationManager *appMan, int *state)
{
    Heap_Create(HEAP_ID_APPLICATION, HEAP_ID_OPTIONS_MENU, HEAP_SIZE);
    RunSetup *setup = ApplicationManager_NewData(appMan, sizeof(RunSetup), HEAP_ID_OPTIONS_MENU);
    memset(setup, 0, sizeof(*setup));
    RunSetup_InitValues(setup);
    return TRUE;
}

static BOOL RunSetup_Main(ApplicationManager *appMan, int *state)
{
    RunSetup *setup = ApplicationManager_Data(appMan);

    switch (*state) {
    case STATE_SETUP:
        RunSetup_SetupGraphics(setup);
        StartScreenFade(FADE_BOTH_SCREENS, FADE_TYPE_BRIGHTNESS_IN, FADE_TYPE_BRIGHTNESS_IN, COLOR_BLACK, 6, 1, HEAP_ID_OPTIONS_MENU);
        *state = STATE_FADE_IN;
        break;
    case STATE_FADE_IN:
        if (IsScreenFadeDone()) {
            *state = STATE_INPUT;
        }
        break;
    case STATE_INPUT:
        AutoplayTest_UI("run_setup", *state, setup->visible[setup->cursor], RunSetup_PackValues(setup));
        if (!RunSetup_HandleInput(setup)) {
            StartScreenFade(FADE_BOTH_SCREENS, FADE_TYPE_BRIGHTNESS_OUT, FADE_TYPE_BRIGHTNESS_OUT, COLOR_BLACK, 6, 1, HEAP_ID_OPTIONS_MENU);
            *state = STATE_FADE_OUT;
        }
        break;
    case STATE_FADE_OUT:
        if (IsScreenFadeDone()) {
            *state = STATE_TEARDOWN;
        }
        break;
    case STATE_TEARDOWN:
        RunSetup_TeardownGraphics(setup);
        return TRUE;
    }
    return FALSE;
}

static BOOL RunSetup_Exit(ApplicationManager *appMan, int *state)
{
    RunSetup *setup = ApplicationManager_Data(appMan);
    SIM_SetMenuBackground(FALSE, 0, SIM_MENU_BACKGROUND_EXTEND_EDGES);

    if (setup->start) {
        // In memory until the first save writes it next to the new save.
        RunConfig run;
        RunSetup_BuildConfig(setup->values, &run);
        RunConfig_Begin(&run, CARD_PortSavePath);
        EnqueueApplication(FS_OVERLAY_ID(game_start), &gGameStartRowanIntroAppTemplate);
    } else {
        EnqueueApplication(FS_OVERLAY_ID(main_menu), &gMainMenuAppTemplate);
    }

    ApplicationManager_FreeData(appMan);
    Heap_Destroy(HEAP_ID_OPTIONS_MENU);
    return TRUE;
}

const ApplicationManagerTemplate gRunSetupAppTemplate = {
    RunSetup_Init,
    RunSetup_Main,
    RunSetup_Exit,
    FS_OVERLAY_ID_NONE
};
