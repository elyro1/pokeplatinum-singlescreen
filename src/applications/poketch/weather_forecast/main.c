#include <nitro.h>
#include <string.h>

#include "constants/heap.h"
#include "constants/overworld_weather.h"
#include "generated/text_banks.h"

#include "applications/poketch/poketch_animation.h"
#include "applications/poketch/poketch_graphics.h"
#include "applications/poketch/poketch_map.h"
#include "applications/poketch/poketch_system.h"
#include "field/field_system.h"
#include "port/debug/autoplay_test.h"
#include "port/gameplay/moving_weather.h"

#include "bg_window.h"
#include "field_overworld_weather.h"
#include "font.h"
#include "graphics.h"
#include "heap.h"
#include "inlines.h"
#include "map_header.h"
#include "map_matrix.h"
#include "message.h"
#include "message_util.h"
#include "string_gf.h"
#include "string_template.h"
#include "sys_task.h"
#include "sys_task_manager.h"
#include "text.h"

#include "res/graphics/poketch/poketch.naix"
#include "res/sound/pl_sound_data.naix"
#include "res/text/bank/poketch_weather_forecast.h"

// Sinnoh with a mark wherever there is weather, now or some hours on.

#define BG_LAYER       BG_LAYER_SUB_2
#define WINDOW_X       2
#define WINDOW_Y       2
#define WINDOW_WIDTH   24
#define WINDOW_HEIGHT  20
#define BASE_TILE      1
#define COLOR_DARK     1
#define COLOR_LIGHT    4
#define COLOR_SHADOW   8
#define MARK_SIZE      9
#define MARK_DISTANCE  11 // Pixels; marks closer than this would run into each other.
#define PLACES_MAX     320 // Map squares on land
#define REFRESH_FRAMES 60
#define FIRST_ROW      5 // Of the region's map squares that the Pokétch's map shows

static const u8 sHoursAhead[] = { 0, 1, 2, 3, 4, 6, 9, 12 };

typedef struct ForecastView {
    int step;
    int playerX, playerZ;
    int hour, minute;
    u8 here;
    u8 weather[PLACES_MAX];
} ForecastView;

typedef struct Place {
    u16 map;
    u8 x, z;
} Place;

typedef struct Forecast {
    u8 state;
    u8 shouldExit;
    int refreshFrames;
    ForecastView view;
    int placeCount;
    Place places[PLACES_MAX];
    PoketchSystem *poketchSys;
    BgConfig *bgConfig;
    Window window;
    void *charFile, *screenFile;
    NNSG2dCharacterData *chars;
    NNSG2dScreenData *screen;
    MessageLoader *loader;
    PoketchAnimation_SpriteData spriteData;
    PoketchAnimation_AnimatedSpriteData *player;
} Forecast;

enum ForecastState {
    STATE_LOAD,
    STATE_LOADED,
    STATE_SHOW,
};

enum ForecastMark {
    MARK_CLOUDS,
    MARK_RAIN,
    MARK_HEAVY_RAIN,
    MARK_THUNDERSTORM,
    MARK_SNOW,
    MARK_HEAVY_SNOW,
    MARK_FOG,
    MARK_DUST,
    MARK_COUNT,
};

// # dark, - shade, anything else as it was; a light edge goes around them.
static const char *const sMarks[MARK_COUNT][MARK_SIZE] = {
    [MARK_CLOUDS] = {
        "         ",
        "   ---   ",
        "  -   -  ",
        " -    -- ",
        "-       -",
        "-       -",
        " ------- ",
        "         ",
        "         ",
    },
    [MARK_RAIN] = {
        "   ###   ",
        "  #####  ",
        " ####### ",
        "#########",
        " ####### ",
        "         ",
        "   #   # ",
        "  #   #  ",
        "         ",
    },
    [MARK_HEAVY_RAIN] = {
        "   ###   ",
        " ####### ",
        "#########",
        " ####### ",
        "         ",
        "  #  #  #",
        " #  #  # ",
        "#  #  #  ",
        "         ",
    },
    [MARK_THUNDERSTORM] = {
        "   ###   ",
        " ####### ",
        "#########",
        " ####### ",
        "    ##   ",
        "   ##    ",
        "  #####  ",
        "    ##   ",
        "   #     ",
    },
    [MARK_SNOW] = {
        "    #    ",
        " #  #  # ",
        "  #   #  ",
        "    #    ",
        "## ### ##",
        "    #    ",
        "  #   #  ",
        " #  #  # ",
        "    #    ",
    },
    [MARK_HEAVY_SNOW] = {
        "   ###   ",
        " ####### ",
        "#########",
        " ####### ",
        "         ",
        " #  #  # ",
        "         ",
        "   #  #  ",
        "         ",
    },
    [MARK_FOG] = {
        "         ",
        " ##   ## ",
        "#  ###  #",
        "         ",
        " ##   ## ",
        "#  ###  #",
        "         ",
        " ##   ## ",
        "#  ###  #",
    },
    [MARK_DUST] = {
        "#   #   #",
        "  -   -  ",
        " #   #   ",
        "   -   - ",
        "#   #   #",
        "  -   -  ",
        " #   #   ",
        "   -   - ",
        "#   #   #",
    },
};

static const struct {
    u16 message;
    u8 mark;
} sWeathers[] = {
    [OVERWORLD_WEATHER_CLEAR] = { PoketchWeatherForecast_Text_Clear, MARK_COUNT },
    [OVERWORLD_WEATHER_CLOUDY] = { PoketchWeatherForecast_Text_Cloudy, MARK_CLOUDS },
    [OVERWORLD_WEATHER_RAINING] = { PoketchWeatherForecast_Text_Rain, MARK_RAIN },
    [OVERWORLD_WEATHER_HEAVY_RAIN] = { PoketchWeatherForecast_Text_HeavyRain, MARK_HEAVY_RAIN },
    [OVERWORLD_WEATHER_THUNDERSTORM] = { PoketchWeatherForecast_Text_Thunderstorm, MARK_THUNDERSTORM },
    [OVERWORLD_WEATHER_SNOWING] = { PoketchWeatherForecast_Text_Snow, MARK_SNOW },
    [OVERWORLD_WEATHER_HEAVY_SNOW] = { PoketchWeatherForecast_Text_HeavySnow, MARK_HEAVY_SNOW },
    [OVERWORLD_WEATHER_BLIZZARD] = { PoketchWeatherForecast_Text_Blizzard, MARK_HEAVY_SNOW },
    [OVERWORLD_WEATHER_SLOW_ASHFALL] = { PoketchWeatherForecast_Text_Ash, MARK_DUST },
    [OVERWORLD_WEATHER_SANDSTORM] = { PoketchWeatherForecast_Text_Sandstorm, MARK_DUST },
    [OVERWORLD_WEATHER_FOG] = { PoketchWeatherForecast_Text_Fog, MARK_FOG },
    [OVERWORLD_WEATHER_DEEP_FOG] = { PoketchWeatherForecast_Text_Fog, MARK_FOG },
};

// The first to find room are the ones that matter most.
static const u8 sMarkOrder[MARK_COUNT] = { MARK_THUNDERSTORM, MARK_HEAVY_RAIN, MARK_HEAVY_SNOW, MARK_RAIN, MARK_SNOW, MARK_DUST, MARK_FOG, MARK_CLOUDS };

// Weather without a mark, such as the canopy of Eterna Forest, is as good as none.
static int KnownWeather(int weather)
{
    return weather < NELEMS(sWeathers) && sWeathers[weather].message != 0 ? weather : OVERWORLD_WEATHER_CLEAR;
}

static void FindPlaces(Forecast *forecast)
{
    MainMapMatrixData *matrix = MainMapMatrixData_Load(HEAP_ID_POKETCH_APP);
    for (int z = FIRST_ROW; z < MAP_MATRIX_MAX_HEIGHT; z++) {
        for (int x = 0; x < MAP_MATRIX_MAX_WIDTH; x++) {
            int map = MainMapMatrixData_GetMapHeaderIDAtCoords(matrix, x, z);
            // Places that keep a weather of their own count too; it says nothing of islands nobody told the player of.
            if (forecast->placeCount < PLACES_MAX && (MovingWeather_Covers(map) || KnownWeather(MapHeader_GetWeatherType(map)) != OVERWORLD_WEATHER_CLEAR)) {
                forecast->places[forecast->placeCount++] = (Place) { map, x, z };
            }
        }
    }
    MainMapMatrixData_Free(matrix);
}

static void BuildView(Forecast *forecast, ForecastView *view, int step)
{
    FieldSystem *field = PoketchSystem_GetFieldSystem(forecast->poketchSys);
    int seconds = sHoursAhead[step] * 3600;
    memset(view, 0, sizeof(*view));
    view->step = step;
    PoketchMap_GetPlayerLocation(field, &view->playerX, &view->playerZ);
    int minute = MovingWeather_Now(field) / 60 % (24 * 60);
    view->hour = (minute / 60 + sHoursAhead[step]) % 24;
    view->minute = minute % 60;
    for (int i = 0; i < forecast->placeCount; i++) {
        const Place *place = &forecast->places[i];
        // Neighboring squares are mostly of the same map.
        view->weather[i] = i > 0 && place->map == forecast->places[i - 1].map
            ? view->weather[i - 1]
            : KnownWeather(FieldSystem_GetWeatherAhead(field, place->map, seconds));
        if (place->x == view->playerX && place->z == view->playerZ) {
            view->here = view->weather[i];
        }
    }
}

static void PutPixel(Forecast *forecast, int x, int y, int color)
{
    if (x < 0 || y < 0 || x >= WINDOW_WIDTH * 8 || y >= WINDOW_HEIGHT * 8) {
        return;
    }
    u8 *pixels = (u8 *)forecast->window.pixels + (y / 8 * WINDOW_WIDTH + x / 8) * 32 + y % 8 * 4 + x % 8 / 2;
    *pixels = x & 1 ? (*pixels & 0x0F) | color << 4 : (*pixels & 0xF0) | color;
}

static void DrawMap(Forecast *forecast)
{
    const u16 *tilemap = (const u16 *)forecast->screen->rawData;
    const u8 *tiles = forecast->chars->pRawData;
    int columns = forecast->screen->screenWidth / 8;
    for (int y = 0; y < WINDOW_HEIGHT * 8; y++) {
        for (int x = 0; x < WINDOW_WIDTH * 8; x++) {
            u16 entry = tilemap[(y / 8 + WINDOW_Y) * columns + x / 8 + WINDOW_X];
            int tileX = entry & 0x400 ? 7 - x % 8 : x % 8, tileY = entry & 0x800 ? 7 - y % 8 : y % 8;
            u8 pair = tiles[(entry & 0x3FF) * 32 + tileY * 4 + tileX / 2];
            PutPixel(forecast, x, y, tileX & 1 ? pair >> 4 : pair & 0xF);
        }
    }
}

static BOOL IsInk(int mark, int x, int y)
{
    return x >= 0 && y >= 0 && x < MARK_SIZE && y < MARK_SIZE && sMarks[mark][y][x] != ' ';
}

static void DrawMark(Forecast *forecast, int mark, int left, int top)
{
    for (int y = -1; y <= MARK_SIZE; y++) {
        for (int x = -1; x <= MARK_SIZE; x++) {
            if (IsInk(mark, x, y)) {
                PutPixel(forecast, left + x, top + y, sMarks[mark][y][x] == '#' ? COLOR_DARK : COLOR_SHADOW);
            } else if (IsInk(mark, x - 1, y) || IsInk(mark, x + 1, y) || IsInk(mark, x, y - 1) || IsInk(mark, x, y + 1)) {
                PutPixel(forecast, left + x, top + y, COLOR_LIGHT);
            }
        }
    }
}

static void DrawMarks(Forecast *forecast)
{
    struct {
        s16 x, y;
    } drawn[PLACES_MAX];
    int count = 0;
    for (int order = 0; order < MARK_COUNT; order++) {
        for (int i = 0; i < forecast->placeCount; i++) {
            int mark = sWeathers[forecast->view.weather[i]].mark;
            if (mark != sMarkOrder[order]) {
                continue;
            }
            u32 x, y;
            BOOL room = TRUE;
            PoketchMap_GetPositionOnMap(forecast->places[i].x, forecast->places[i].z, &x, &y);
            for (int j = 0; j < count && room; j++) {
                room = MATH_ABS(drawn[j].x - (int)x) >= MARK_DISTANCE || MATH_ABS(drawn[j].y - (int)y) >= MARK_DISTANCE;
            }
            if (room) {
                drawn[count].x = x;
                drawn[count++].y = y;
                DrawMark(forecast, mark, x - WINDOW_X * 8 - MARK_SIZE / 2, y - WINDOW_Y * 8 - MARK_SIZE / 2);
            }
        }
    }
}

static void Print(Forecast *forecast, StringTemplate *template, int message, int x, int y, BOOL alignRight)
{
    String *string = MessageUtil_ExpandedString(template, forecast->loader, message, HEAP_ID_POKETCH_APP);
    if (alignRight) {
        x -= Font_CalcStringWidth(FONT_SYSTEM, string, 0);
    }
    Text_AddPrinterWithParamsAndColor(&forecast->window, FONT_SYSTEM, string, x, y, TEXT_SPEED_NO_TRANSFER, TEXT_COLOR(COLOR_DARK, COLOR_SHADOW, 0), NULL);
    String_Free(string);
}

static void Draw(Forecast *forecast)
{
    const ForecastView *view = &forecast->view;
    StringTemplate *template = StringTemplate_Default(HEAP_ID_POKETCH_APP);
    DrawMap(forecast);
    DrawMarks(forecast);
    // The corners that the region leaves free: when, and what the weather is where the player is.
    StringTemplate_SetNumber(template, 0, sHoursAhead[view->step], 2, PADDING_MODE_NONE, CHARSET_MODE_EN);
    Print(forecast, template, view->step == 0 ? PoketchWeatherForecast_Text_Now : PoketchWeatherForecast_Text_Hours, 4, 0, FALSE);
    StringTemplate_SetNumber(template, 0, view->hour, 2, PADDING_MODE_ZEROES, CHARSET_MODE_EN);
    StringTemplate_SetNumber(template, 1, view->minute, 2, PADDING_MODE_ZEROES, CHARSET_MODE_EN);
    Print(forecast, template, PoketchWeatherForecast_Text_Clock, 4, 14, FALSE);
    Print(forecast, template, sWeathers[view->here].message, WINDOW_WIDTH * 8 - 4, WINDOW_HEIGHT * 8 - 16, TRUE);
    Window_LoadTiles(&forecast->window);
    StringTemplate_Free(template);

    u32 x, y;
    PoketchMap_GetPositionOnMap(view->playerX, view->playerZ, &x, &y);
    PoketchAnimation_SetSpritePosition(forecast->player, x << FX32_SHIFT, y << FX32_SHIFT);
}

static void Load(Forecast *forecast)
{
    static const BgTemplate bgTemplate = {
        .bufferSize = 0x800,
        .screenSize = BG_SCREEN_SIZE_256x256,
        .colorMode = GX_BG_COLORMODE_16,
        .screenBase = GX_BG_SCRBASE_0x7000,
        .charBase = GX_BG_CHARBASE_0x00000,
        .bgExtPltt = GX_BG_EXTPLTT_01,
        .priority = 2,
    };
    static const PoketchAnimation_AnimationData playerAnim = {
        .animIdx = 0,
        .flip = NNS_G2D_RENDERERFLIP_NONE,
        .oamPriority = 2,
        .priority = 1,
        .hasAffineTransform = FALSE,
    };

    forecast->charFile = Graphics_GetCharData(NARC_INDEX_GRAPHIC__POKETCH, map_bg_tiles_NCGR_lz, TRUE, &forecast->chars, HEAP_ID_POKETCH_APP);
    forecast->screenFile = Graphics_GetScrnData(NARC_INDEX_GRAPHIC__POKETCH, marking_map_NSCR_lz, TRUE, &forecast->screen, HEAP_ID_POKETCH_APP);
    forecast->loader = MessageLoader_Init(MSG_LOADER_LOAD_ON_DEMAND, NARC_INDEX_MSGDATA__PL_MSG, TEXT_BANK_POKETCH_WEATHER_FORECAST, HEAP_ID_POKETCH_APP);

    Bg_InitFromTemplate(forecast->bgConfig, BG_LAYER, &bgTemplate, BG_TYPE_STATIC);
    Bg_FillTilesRange(forecast->bgConfig, BG_LAYER, COLOR_LIGHT, 1, 0);
    Bg_ClearTilemap(forecast->bgConfig, BG_LAYER);
    PoketchGraphics_LoadActivePalette(0, 0);
    Window_Add(forecast->bgConfig, &forecast->window, BG_LAYER, WINDOW_X, WINDOW_Y, WINDOW_WIDTH, WINDOW_HEIGHT, 0, BASE_TILE);
    Window_PutToTilemap(&forecast->window);

    Graphics_LoadObjectTiles(NARC_INDEX_GRAPHIC__POKETCH, map_NCGR_lz, DS_SCREEN_SUB, 0, 0, TRUE, HEAP_ID_POKETCH_APP);
    PoketchAnimation_LoadSpriteFromNARC(&forecast->spriteData, NARC_INDEX_GRAPHIC__POKETCH, map_cell_NCER_lz, map_anim_NANR_lz, HEAP_ID_POKETCH_APP);
    forecast->player = PoketchAnimation_SetupNewAnimatedSprite(PoketchGraphics_GetAnimationManager(), &playerAnim, &forecast->spriteData);

    FindPlaces(forecast);
    BuildView(forecast, &forecast->view, 0);
    Draw(forecast);
    Bg_CopyTilemapBufferToVRAM(forecast->bgConfig, BG_LAYER);
    GXSDispCnt dispCnt = GXS_GetDispCnt();
    GXS_SetVisiblePlane(dispCnt.visiblePlane | GX_PLANEMASK_BG2);
}

static void Free(Forecast *forecast)
{
    if (forecast->state != STATE_LOAD) {
        PoketchAnimation_RemoveAnimatedSprite(PoketchGraphics_GetAnimationManager(), forecast->player);
        PoketchAnimation_FreeSpriteData(&forecast->spriteData);
        Window_Remove(&forecast->window);
        Bg_FreeTilemapBuffer(forecast->bgConfig, BG_LAYER);
        MessageLoader_Free(forecast->loader);
        Heap_Free(forecast->screenFile);
        Heap_Free(forecast->charFile);
    }
    Heap_Free(forecast);
}

static int GetStep(Forecast *forecast)
{
    u32 x, y, keys = PoketchSystem_GetMenuPressedKeys(forecast->poketchSys);
    if (forecast->poketchSys->menuActive) {
        PoketchGraphics_SetMenuFocus(PoketchSystem_GetTaskData(), 0, 0, FALSE);
    }
    if (keys & PAD_KEY_LEFT) {
        return -1;
    }
    return keys & (PAD_BUTTON_A | PAD_KEY_RIGHT) || PoketchSystem_GetDisplayTappedCoords(&x, &y);
}

static void Update(Forecast *forecast)
{
    AutoplayTest_Watch("forecast", forecast->view.step, forecast->view.here, forecast->placeCount);
    int step = GetStep(forecast);
    if (step == 0 && --forecast->refreshFrames > 0) {
        return;
    }
    if (step != 0) {
        PoketchSystem_PlaySoundEffect(SEQ_SE_DP_POKETCH_003_sseq);
    }
    forecast->refreshFrames = REFRESH_FRAMES;
    ForecastView view;
    BuildView(forecast, &view, (forecast->view.step + step + NELEMS(sHoursAhead)) % NELEMS(sHoursAhead));
    if (memcmp(&view, &forecast->view, sizeof(view)) != 0) {
        forecast->view = view;
        Draw(forecast);
    }
}

static void Task_Main(SysTask *task, void *data)
{
    Forecast *forecast = data;
    PoketchSystem *poketchSys = forecast->poketchSys;
    // The system waits for an app to say it has loaded before it asks it to leave.
    switch (forecast->state) {
    case STATE_LOAD:
        Load(forecast);
        forecast->state = STATE_LOADED;
        break;
    case STATE_LOADED:
        PoketchSystem_NotifyAppLoaded(poketchSys);
        forecast->state = STATE_SHOW;
        break;
    case STATE_SHOW:
        if (!forecast->shouldExit) {
            Update(forecast);
            break;
        }
        Free(forecast);
        SysTask_Done(task);
        PoketchSystem_NotifyAppUnloaded(poketchSys);
        break;
    }
}

static BOOL New(void **appData, PoketchSystem *poketchSys, BgConfig *bgConfig, u32 appID)
{
    Forecast *forecast = Heap_Alloc(HEAP_ID_POKETCH_APP, sizeof(Forecast));
    if (forecast == NULL) {
        return FALSE;
    }
    memset(forecast, 0, sizeof(*forecast));
    forecast->poketchSys = poketchSys;
    forecast->bgConfig = PoketchGraphics_GetBgConfig();
    forecast->refreshFrames = REFRESH_FRAMES;
    if (SysTask_Start(Task_Main, forecast, 1) == NULL) {
        Heap_Free(forecast);
        return FALSE;
    }
    *appData = forecast;
    return TRUE;
}

static void Exit(void *appData)
{
    ((Forecast *)appData)->shouldExit = TRUE;
}

void PoketchAppStaticInit_WeatherForecast()
{
    PoketchSystem_SetAppFunctions(New, Exit);
}
