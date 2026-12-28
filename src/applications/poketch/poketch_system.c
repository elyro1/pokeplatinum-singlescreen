#include "applications/poketch/poketch_system.h"

#include <nitro.h>
#include <string.h>

#include "generated/genders.h"

#include "applications/poketch/poketch_app_picker.h"
#include "applications/poketch/poketch_button.h"
#include "applications/poketch/poketch_graphics.h"
#include "applications/poketch/poketch_task.h"
#include "field/field_system_decl.h"

#include "bg_window.h"
#include "enums.h"
#include "field_system.h"
#include "field_task.h"
#include "game_overlay.h"
#include "heap.h"
#include "inlines.h"
#include "poketch_memory.h"
#include "save_player.h"
#include "savedata.h"
#include "sound_playback.h"
#include "sys_task.h"
#include "system.h"
#include "touch_pad.h"
#include "touch_screen.h"
#include "trainer_info.h"

#include "res/sound/pl_sound_data.naix"

FS_EXTERN_OVERLAY(poketch_digital_watch);
FS_EXTERN_OVERLAY(poketch_stopwatch);
FS_EXTERN_OVERLAY(poketch_calculator);
FS_EXTERN_OVERLAY(poketch_memo_pad);
FS_EXTERN_OVERLAY(poketch_analog_watch);
FS_EXTERN_OVERLAY(poketch_dot_artist);
FS_EXTERN_OVERLAY(poketch_party_status);
FS_EXTERN_OVERLAY(poketch_friendship_checker);
FS_EXTERN_OVERLAY(poketch_dowsing_machine);
FS_EXTERN_OVERLAY(poketch_counter);
FS_EXTERN_OVERLAY(poketch_pedometer);
FS_EXTERN_OVERLAY(poketch_backlight_toggle);
FS_EXTERN_OVERLAY(poketch_unused_1);
FS_EXTERN_OVERLAY(poketch_unused_2);
FS_EXTERN_OVERLAY(poketch_daycare_checker);
FS_EXTERN_OVERLAY(poketch_roulette);
FS_EXTERN_OVERLAY(poketch_coin_toss);
FS_EXTERN_OVERLAY(poketch_move_tester);
FS_EXTERN_OVERLAY(poketch_matchup_checker);
FS_EXTERN_OVERLAY(poketch_alarm_clock);
FS_EXTERN_OVERLAY(poketch_kitchen_timer);
FS_EXTERN_OVERLAY(poketch_marking_map);
FS_EXTERN_OVERLAY(poketch_berry_searcher);
FS_EXTERN_OVERLAY(poketch_color_changer);
FS_EXTERN_OVERLAY(poketch_calendar);
FS_EXTERN_OVERLAY(poketch_link_searcher);
FS_EXTERN_OVERLAY(poketch_trainer_counter);
FS_EXTERN_OVERLAY(poketch_pokemon_history);
FS_EXTERN_OVERLAY(poketch_unused_4);
#ifdef SDK_PORT
FS_EXTERN_OVERLAY(poketch_route_encounters);
FS_EXTERN_OVERLAY(poketch_weather_forecast);
#endif

static PoketchSystem *PoketchSystem_GetFromFieldSystem(void);
static BOOL PoketchSystem_InitInternal(PoketchSystem *poketchSys);
static void PoketchSystem_Shutdown(PoketchSystem *poketchSys);
static void PoketchSystem_MainTask(SysTask *task, void *system);
static void PoketchSystem_PostRender(SysTask *, void *system);
static void PoketchSystem_SetState(PoketchSystem *poketchSys, u32 state);
static void PoketchEvent_InitApp(PoketchSystem *poketchSys);
static void PoketchEvent_UpdateApp(PoketchSystem *poketchSys);
static void PoketchEvent_OnAppChange(PoketchSystem *poketchSys);
static void PoketchEvent_OnShutdown(PoketchSystem *poketchSys);
static void PoketchSystem_LoadApp(PoketchSystem *poketchSys, int appID);
static void PoketchSystem_UnloadApp(PoketchSystem *poketchSys);
static void PoketchSystem_InitApp(PoketchSystem *poketchSys, u32 param1);
static BOOL PoketchSystem_IsAppInitialized(PoketchSystem *poketchSys);
static void PoketchSystem_ShutdownApp(PoketchSystem *poketchSys);
static BOOL PoketchSystem_IsAppShutdown(PoketchSystem *poketchSys);
static BOOL PoketchSystem_ButtonInit(PoketchSystem *poketchSys);
static void PoketchSystem_ButtonShutdown(PoketchSystem *poketchSys);
static void PoketchSystem_ButtonUpdate(PoketchSystem *poketchSys);
static void PoketchSystem_OnButtonEvent(u32 buttonID, u32 buttonEvent, u32 touchEvent, void *system);
static BOOL PoketchSystem_StartTaskIfNotActive(PoketchGraphics_TaskData *taskData, u32 taskId);
static inline BOOL PoketchSystem_InsideScreenBounds(u32 x, u32 y);
#ifdef SDK_PORT
static void PoketchSystem_UpdateAppPicker(PoketchSystem *poketchSys);
#endif

#ifdef SDK_PORT
// PoketchEvent_UpdateApp sub-states for the app picker, after the retail ones.
enum {
    APP_PICKER_STATE_CONCEAL = 5,
    APP_PICKER_STATE_SHUTDOWN_APP,
    APP_PICKER_STATE_BROWSE,
    APP_PICKER_STATE_CLOSE,
};
#endif

#ifdef SDK_PORT
static void (*PoketchOverlayLoadFunctions[])(void) = {
    PoketchAppStaticInit_DigitalWatch,
    PoketchAppStaticInit_Calculator,
    PoketchAppStaticInit_MemoPad,
    PoketchAppStaticInit_Pedometer,
    PoketchAppStaticInit_PartyStatus,
    PoketchAppStaticInit_FriendshipChecker,
    PoketchAppStaticInit_DowsingMachine,
    PoketchAppStaticInit_BerrySearcher,
    PoketchAppStaticInit_DaycareChecker,
    PoketchAppStaticInit_PokemonHistory,
    PoketchAppStaticInit_Counter,
    PoketchAppStaticInit_AnalogWatch,
    PoketchAppStaticInit_MarkingMap,
    PoketchAppStaticInit_LinkSearcher,
    PoketchAppStaticInit_CoinToss,
    PoketchAppStaticInit_MoveTester,
    PoketchAppStaticInit_Calendar,
    PoketchAppStaticInit_DotArtist,
    PoketchAppStaticInit_Roulette,
    PoketchAppStaticInit_TrainerCounter,
    PoketchAppStaticInit_KitchenTimer,
    PoketchAppStaticInit_ColorChanger,
    PoketchAppStaticInit_MatchupChecker,
    PoketchAppStaticInit_Stopwatch,
    PoketchAppStaticInit_AlarmClock,
    PoketchAppStaticInit_RouteEncounters,
    PoketchAppStaticInit_WeatherForecast,
};
#endif

// The order of this array determines the app order in the poketch.
static const struct {
    int appID;
    FSOverlayID overlayID;
} sAppOverlayIDs[] = {
    { POKETCH_APPID_DIGITALWATCH, FS_OVERLAY_ID(poketch_digital_watch) },
    { POKETCH_APPID_STOPWATCH, FS_OVERLAY_ID(poketch_stopwatch) },
    { POKETCH_APPID_CALCULATOR, FS_OVERLAY_ID(poketch_calculator) },
    { POKETCH_APPID_MEMOPAD, FS_OVERLAY_ID(poketch_memo_pad) },
    { POKETCH_APPID_ANALOGWATCH, FS_OVERLAY_ID(poketch_analog_watch) },
    { POKETCH_APPID_DOTART, FS_OVERLAY_ID(poketch_dot_artist) },
    { POKETCH_APPID_PARTYSTATUS, FS_OVERLAY_ID(poketch_party_status) },
    { POKETCH_APPID_FRIENDSHIPCHECKER, FS_OVERLAY_ID(poketch_friendship_checker) },
    { POKETCH_APPID_DOWSINGMACHINE, FS_OVERLAY_ID(poketch_dowsing_machine) },
    { POKETCH_APPID_COUNTER, FS_OVERLAY_ID(poketch_counter) },
    { POKETCH_APPID_PEDOMETER, FS_OVERLAY_ID(poketch_pedometer) },
    { POKETCH_APPID_DAYCARECHECKER, FS_OVERLAY_ID(poketch_daycare_checker) },
    { POKETCH_APPID_ROULETTE, FS_OVERLAY_ID(poketch_roulette) },
    { POKETCH_APPID_COINTOSS, FS_OVERLAY_ID(poketch_coin_toss) },
    { POKETCH_APPID_MOVETESTER, FS_OVERLAY_ID(poketch_move_tester) },
    { POKETCH_APPID_MATCHUPCHECKER, FS_OVERLAY_ID(poketch_matchup_checker) },
    { POKETCH_APPID_ALARMCLOCK, FS_OVERLAY_ID(poketch_alarm_clock) },
    { POKETCH_APPID_KITCHENTIMER, FS_OVERLAY_ID(poketch_kitchen_timer) },
    { POKETCH_APPID_MARKINGMAP, FS_OVERLAY_ID(poketch_marking_map) },
    { POKETCH_APPID_BERRYSEARCHER, FS_OVERLAY_ID(poketch_berry_searcher) },
    { POKETCH_APPID_COLORCHANGER, FS_OVERLAY_ID(poketch_color_changer) },
    { POKETCH_APPID_CALENDAR, FS_OVERLAY_ID(poketch_calendar) },
    { POKETCH_APPID_LINKSEARCHER, FS_OVERLAY_ID(poketch_link_searcher) },
    { POKETCH_APPID_TRAINERCOUNTER, FS_OVERLAY_ID(poketch_trainer_counter) },
    { POKETCH_APPID_POKEMONHISTORY, FS_OVERLAY_ID(poketch_pokemon_history) },
#ifdef SDK_PORT
    { POKETCH_APPID_ROUTEENCOUNTERS, FS_OVERLAY_ID(poketch_route_encounters) },
    { POKETCH_APPID_WEATHERFORECAST, FS_OVERLAY_ID(poketch_weather_forecast) },
#endif
};

static PoketchSystem *PoketchSystem_GetFromFieldSystem(void)
{
    return FieldSystem_GetPoketchSystem();
}

void PoketchSystem_Create(FieldSystem *fieldSystem, PoketchSystem **poketchSys, SaveData *saveData, BgConfig *bgl, NNSG2dOamManagerInstance *oamManager)
{
    Heap_Create(HEAP_ID_APPLICATION, HEAP_ID_POKETCH_MAIN, HEAP_SIZE_POKETCH_MAIN);
    Heap_Create(HEAP_ID_APPLICATION, HEAP_ID_POKETCH_APP, HEAP_SIZE_POKETCH_APP);

    PoketchSystem *new_system = Heap_Alloc(HEAP_ID_POKETCH_MAIN, sizeof(PoketchSystem));

    if (new_system != NULL) {
        *poketchSys = new_system;

        new_system->fieldSystem = fieldSystem;
        new_system->saveData = saveData;
        new_system->poketch = SaveData_GetPoketch(saveData);
        new_system->bgl = bgl;
        new_system->oamManager = oamManager;

        if (PoketchSystem_InitInternal(new_system)) {
            EnableTouchPad();
            InitializeTouchPad(4);

            new_system->poketchSysPtr = poketchSys;
            new_system->postRenderTask = SysTask_Start(PoketchSystem_PostRender, new_system, 4);

            SysTask_Start(PoketchSystem_MainTask, new_system, 0);
        }
    }
}

void PoketchSystem_StartShutdown(PoketchSystem *poketchSys)
{
#ifdef SDK_PORT
    poketchSys->menuActive = FALSE;
    poketchSys->menuButtonTimer = 0;
#endif
    if (poketchSys->systemState != POKETCH_SYSTEM_SHUTDOWN && poketchSys->systemState != POKETCH_SYSTEM_UNLOAD) {
        PoketchSystem_SetState(poketchSys, POKETCH_SYSTEM_SHUTDOWN);
    }
}

BOOL PoketchSystem_IsSystemShutdown(PoketchSystem *poketchSys)
{
    return poketchSys == NULL;
}

#ifdef SDK_PORT
static void PoketchSystem_ResetMenuCursor(PoketchSystem *sys)
{
    sys->menuButton = 0;
    // Start in the center of a Dot Artist cell.
    sys->menuX = POKETCH_SCREEN_MIN_X + 11 * 8 + 4;
    sys->menuY = POKETCH_SCREEN_MIN_Y + 9 * 8 + 4;
}

void PoketchSystem_SetMenuActive(PoketchSystem *poketchSys, BOOL active)
{
    PoketchGraphics_SetMenuFocus(poketchSys->taskData, 0, 0, FALSE);
    PoketchSystem_ResetMenuCursor(poketchSys);
    poketchSys->menuActive = active;
    poketchSys->menuButtonTimer = 0;
    poketchSys->menuAppInputEnabled = FALSE;
    poketchSys->menuAWaitForRelease = TRUE;
    poketchSys->menuAHeld = FALSE;
    poketchSys->menuPressedKeys = 0;
    poketchSys->menuAEvent = BUTTON_MANAGER_STATE_NULL;
    poketchSys->menuATouchEvent = BUTTON_TOUCH_DOWN;
    poketchSys->touchingScreen = FALSE;
    poketchSys->buttonState = BUTTON_MANAGER_STATE_NULL;
}

void PoketchSystem_SetMenuAppInputEnabled(PoketchSystem *poketchSys, BOOL enabled)
{
    poketchSys->menuAppInputEnabled = enabled;
}

u32 PoketchSystem_GetMenuPressedKeys(const PoketchSystem *poketchSys)
{
    return poketchSys->menuActive && poketchSys->menuAppInputEnabled && PoketchSystem_IsReadyForMenu(poketchSys) ? poketchSys->menuPressedKeys : 0;
}

BOOL PoketchSystem_IsReadyForMenu(const PoketchSystem *poketchSys)
{
    return poketchSys != NULL
        && poketchSys->systemState == POKETCH_SYSTEM_UPDATE
        && poketchSys->subState == 0
        && poketchSys->appState == POKETCH_APP_STATE_UPDATE
        && !poketchSys->appChanging
        && !poketchSys->appStarting
        && PoketchGraphics_NoActiveTasks(poketchSys->taskData);
}

BOOL PoketchSystem_RequestAppChange(PoketchSystem *poketchSys, enum ButtonDir direction)
{
    if (!PoketchSystem_IsReadyForMenu(poketchSys)
        || !poketchSys->menuActive
        || Poketch_VisibleAppCount(poketchSys->poketch) <= 1
        || (direction != BUTTON_UP && direction != BUTTON_DOWN)) {
        return FALSE;
    }

    // Start the existing asynchronous switch without enabling app touch input
    // or bypassing field-task blocking for any other Poketch operation.
    poketchSys->menuAppInputEnabled = FALSE;
    poketchSys->menuAWaitForRelease = TRUE;
    poketchSys->buttonDir = direction;
    poketchSys->skipApp = FALSE;
    poketchSys->appChanging = TRUE;
    PoketchGraphics_StartTask(poketchSys->taskData, direction == BUTTON_UP ? TASK_UP_PRESSED : TASK_DOWN_PRESSED);
    poketchSys->menuButtonTimer = 6;
    PoketchGraphics_StartTask(poketchSys->taskData, TASK_CONCEAL_SCREEN);
    poketchSys->subState = 1;
    return TRUE;
}

BOOL PoketchSystem_OpenAppPicker(PoketchSystem *poketchSys)
{
    if (!PoketchSystem_IsReadyForMenu(poketchSys) || !poketchSys->menuActive || Poketch_VisibleAppCount(poketchSys->poketch) <= 1) {
        return FALSE;
    }

    // The app is shut down while the picker shows, like during an app change.
    poketchSys->menuAppInputEnabled = FALSE;
    poketchSys->menuAWaitForRelease = TRUE;
    poketchSys->skipApp = FALSE;
    poketchSys->appChanging = TRUE;
    poketchSys->appPickerResult = Poketch_CurrentAppID(poketchSys->poketch);
    Sound_PlayEffect(SEQ_SE_DP_POKETCH_003_sseq);
    PoketchGraphics_StartTask(poketchSys->taskData, TASK_CONCEAL_SCREEN);
    poketchSys->subState = APP_PICKER_STATE_CONCEAL;
    return TRUE;
}

BOOL PoketchSystem_IsAppPickerOpen(const PoketchSystem *poketchSys)
{
    return poketchSys != NULL
        && poketchSys->systemState == POKETCH_SYSTEM_UPDATE
        && poketchSys->subState >= APP_PICKER_STATE_CONCEAL;
}

static void PoketchSystem_UpdateAppPicker(PoketchSystem *poketchSys)
{
    switch (poketchSys->subState) {
    case APP_PICKER_STATE_CONCEAL:
        if (PoketchGraphics_NoActiveTasks(poketchSys->taskData)) {
            PoketchSystem_ShutdownApp(poketchSys);
            poketchSys->subState = APP_PICKER_STATE_SHUTDOWN_APP;
        }
        break;
    case APP_PICKER_STATE_SHUTDOWN_APP:
        if (PoketchSystem_IsAppShutdown(poketchSys)) {
            PoketchSystem_UnloadApp(poketchSys);
            PoketchMemory_ResetActiveAppID();
            poketchSys->appPicker = PoketchAppPicker_New(poketchSys->bgl, poketchSys->poketch, HEAP_ID_POKETCH_APP);
            PoketchGraphics_StartTask(poketchSys->taskData, TASK_REVEAL_SCREEN_2);
            poketchSys->subState = APP_PICKER_STATE_BROWSE;
        }
        break;
    case APP_PICKER_STATE_BROWSE: {
        if (!poketchSys->menuActive || !poketchSys->menuAppInputEnabled || !PoketchGraphics_NoActiveTasks(poketchSys->taskData)) {
            break;
        }

        u32 cancelKeys = gSystem.pressedKeys & (PAD_BUTTON_B | PAD_BUTTON_X | PAD_BUTTON_Y | PAD_BUTTON_SELECT | PAD_BUTTON_START);
        int result = PoketchAppPicker_HandleInput(poketchSys->appPicker, gSystem.pressedKeysRaw, gSystem.pressedKeysRepeatableRaw, cancelKeys);

        if (result != POKETCH_APP_PICKER_BROWSING) {
            if (result != POKETCH_APP_PICKER_CANCEL) {
                poketchSys->appPickerResult = result;
            }
            PoketchGraphics_StartTask(poketchSys->taskData, TASK_CONCEAL_SCREEN);
            poketchSys->subState = APP_PICKER_STATE_CLOSE;
        }
    } break;
    case APP_PICKER_STATE_CLOSE:
        if (PoketchGraphics_NoActiveTasks(poketchSys->taskData)) {
            PoketchAppPicker_Free(poketchSys->appPicker);
            poketchSys->appPicker = NULL;
            Poketch_SetCurrentAppID(poketchSys->poketch, poketchSys->appPickerResult);
            poketchSys->constTaskData.lastAppID = Poketch_CurrentAppID(poketchSys->poketch);
            PoketchSystem_SetState(poketchSys, POKETCH_SYSTEM_CHANGE_APP);
        }
        break;
    }
}
#endif

void PoketchSystem_SendEvent(PoketchSystem *poketchSys, enum PoketchEventID eventID, u32)
{
    switch (eventID) {
    case POKETCH_EVENT_SLEEP:
        break;
    case POKETCH_EVENT_PLAYER_MOVED:
        poketchSys->playerMoving = TRUE;
        break;
    case POKETCH_EVENT_PEDOMETER: {
        u32 step_count = Poketch_StepCount(poketchSys->poketch);

        if (++step_count > POKETCH_PEDOMETER_MAX) {
            step_count = 0;
        }

        Poketch_SetStepCount(poketchSys->poketch, step_count);
        poketchSys->pedometerUpdated = TRUE;
    } break;
    case POKETCH_EVENT_SAVE:
        if (poketchSys->appState == POKETCH_APP_STATE_UPDATE && poketchSys->currAppSave) {
            poketchSys->currAppSave(poketchSys->appSaveData);
        }
        break;
    }
}

BOOL PoketchSystem_IsTapped(PoketchSystem *poketchSys)
{
    return poketchSys->touchingScreen;
}

enum PoketchAppID PoketchSystem_CurrentAppID(PoketchSystem *poketchSys)
{
    return poketchSys->loadedAppID;
}

static BOOL PoketchSystem_InitInternal(PoketchSystem *poketchSys)
{
    if (PoketchGraphics_Main(&(poketchSys->taskData), &(poketchSys->constTaskData), poketchSys->oamManager, poketchSys)) {
        poketchSys->systemState = POKETCH_SYSTEM_INIT;
        poketchSys->subState = 0;
        poketchSys->touchingScreen = FALSE;
        poketchSys->playerMoving = FALSE;
        poketchSys->pedometerUpdated = FALSE;
        poketchSys->appChanging = FALSE;
        poketchSys->appStarting = FALSE;
        poketchSys->loadedAppID = POKETCH_APPID_NONE;
        poketchSys->appState = POKETCH_APP_STATE_NONE;
        poketchSys->buttonState = BUTTON_MANAGER_STATE_NULL;
        poketchSys->buttonDir = BUTTON_UP;
#ifdef SDK_PORT
        poketchSys->menuActive = FALSE;
        poketchSys->menuButtonTimer = 0;
        poketchSys->menuAppInputEnabled = FALSE;
        poketchSys->menuAWaitForRelease = TRUE;
        poketchSys->menuAHeld = FALSE;
        poketchSys->menuPressedKeys = 0;
        poketchSys->menuAEvent = BUTTON_MANAGER_STATE_NULL;
        poketchSys->menuATouchEvent = BUTTON_TOUCH_DOWN;
        poketchSys->appPicker = NULL;
#endif

        if (PoketchSystem_ButtonInit(poketchSys)) {
            return TRUE;
        }
    }

    return FALSE;
}

static void PoketchSystem_Shutdown(PoketchSystem *poketchSys)
{
    SysTask_Done(poketchSys->postRenderTask);

    PoketchSystem_ButtonShutdown(poketchSys);
    PoketchSystem_UnloadApp(poketchSys);
    PoketchGraphics_Close(poketchSys->taskData);
}

typedef void (*const PoketchEvent)(PoketchSystem *poketchSys);
static PoketchEvent sPoketchEvents[] = {
    PoketchEvent_InitApp,
    PoketchEvent_UpdateApp,
    PoketchEvent_OnAppChange,
    PoketchEvent_OnShutdown
};

static void PoketchSystem_MainTask(SysTask *task, void *system)
{
    PoketchSystem *poketchSys = (PoketchSystem *)system;

    if (poketchSys->systemState < NELEMS(sPoketchEvents)) {
        if (poketchSys->systemState != POKETCH_SYSTEM_INIT) {
            PoketchSystem_ButtonUpdate(poketchSys);
        }

        sPoketchEvents[poketchSys->systemState](poketchSys);
    } else {
        GF_ASSERT(poketchSys->systemState == POKETCH_SYSTEM_UNLOAD);
        *(poketchSys->poketchSysPtr) = NULL;

        PoketchSystem_Shutdown(poketchSys);
        Heap_Free(poketchSys);
        SysTask_Done(task);
        Heap_Destroy(HEAP_ID_POKETCH_MAIN);
        Heap_Destroy(HEAP_ID_POKETCH_APP);
    }
}

static void PoketchSystem_PostRender(SysTask *, void *system)
{
    PoketchSystem *poketchSys = system;

    poketchSys->playerMoving = FALSE;
    poketchSys->pedometerUpdated = FALSE;
}

static void PoketchSystem_SetState(PoketchSystem *poketchSys, u32 state)
{
    poketchSys->systemState = state;
    poketchSys->subState = 0;
}

static void PoketchEvent_InitApp(PoketchSystem *poketchSys)
{
    switch (poketchSys->subState) {
    case 0:
        PoketchGraphics_StartTask(poketchSys->taskData, TASK_SETUP_BACKGROUND);
        poketchSys->subState++;
        break;
    case 1:
        if (PoketchGraphics_TaskIsNotActive(poketchSys->taskData, TASK_SETUP_BACKGROUND)) {
            u32 app_ID = Poketch_CurrentAppID(poketchSys->poketch);

            PoketchSystem_LoadApp(poketchSys, app_ID);
            PoketchSystem_InitApp(poketchSys, app_ID);

            poketchSys->subState++;
        }
        break;
    case 2:
        if (PoketchSystem_IsAppInitialized(poketchSys) == FALSE) {
            break;
        }

        PoketchGraphics_StartTask(poketchSys->taskData, TASK_REVEAL_SCREEN_1);
        poketchSys->subState++;
    case 3:
        if (PoketchGraphics_TaskIsNotActive(poketchSys->taskData, TASK_REVEAL_SCREEN_1)) {
            PoketchSystem_SetState(poketchSys, POKETCH_SYSTEM_UPDATE);
        }
    }
}

static void PoketchEvent_UpdateApp(PoketchSystem *poketchSys)
{
#ifdef SDK_PORT
    if (poketchSys->subState >= APP_PICKER_STATE_CONCEAL) {
        PoketchSystem_UpdateAppPicker(poketchSys);
        return;
    }
#endif
    switch (poketchSys->subState) {
    case 0:
        if (PoketechSystem_IsRunningTask(poketchSys)) {
            return;
        }

        switch (poketchSys->buttonState) {
        case BUTTON_MANAGER_STATE_TAP:
        case BUTTON_MANAGER_STATE_TIMER0:
            poketchSys->skipApp = FALSE;
            poketchSys->appChanging = TRUE;
            PoketchGraphics_StartTask(poketchSys->taskData, TASK_CONCEAL_SCREEN);
            poketchSys->subState++;
            break;
        }
        break;
    case 1:
        if (poketchSys->buttonState == BUTTON_MANAGER_STATE_TAP || poketchSys->buttonState == BUTTON_MANAGER_STATE_TIMER0) {
            poketchSys->skipApp = TRUE;
        }

        if (PoketchGraphics_NoActiveTasks(poketchSys->taskData)) {
            if (poketchSys->buttonDir == BUTTON_UP) {
                poketchSys->constTaskData.lastAppID = Poketch_DecrementAppID(poketchSys->poketch);
            } else {
                poketchSys->constTaskData.lastAppID = Poketch_IncrementAppID(poketchSys->poketch);
            }

            if (poketchSys->skipApp) {
                PoketchGraphics_StartTask(poketchSys->taskData, TASK_LOAD_APP_COUNTER);
                poketchSys->appSkipTimer = 30;
                poketchSys->skipApp = FALSE;
                poketchSys->subState = 4;
            } else {
                poketchSys->appSkipTimer = 3;
                poketchSys->subState = 2;
            }
        }
        break;
    case 2:
        if (poketchSys->buttonState == BUTTON_MANAGER_STATE_TAP || poketchSys->buttonState == BUTTON_MANAGER_STATE_TIMER0) {
            PoketchGraphics_StartTask(poketchSys->taskData, TASK_LOAD_APP_COUNTER);
            poketchSys->appSkipTimer = 30;
            poketchSys->skipApp = FALSE;
            poketchSys->subState = 4;
            break;
        }

        if (poketchSys->appSkipTimer) {
            poketchSys->appSkipTimer--;
        } else {
            PoketchSystem_ShutdownApp(poketchSys);
            poketchSys->subState = 3;
        }
        break;
    case 3:
        if (PoketchSystem_IsAppShutdown(poketchSys)) {
            PoketchSystem_UnloadApp(poketchSys);
            PoketchMemory_ResetActiveAppID();
            PoketchSystem_SetState(poketchSys, POKETCH_SYSTEM_CHANGE_APP);
        }
        break;
    case 4:
        if (poketchSys->buttonState == BUTTON_MANAGER_STATE_TAP || poketchSys->buttonState == BUTTON_MANAGER_STATE_TIMER0) {
            if (poketchSys->buttonDir == BUTTON_UP) {
                poketchSys->constTaskData.lastAppID = Poketch_DecrementAppID(poketchSys->poketch);
            } else {
                poketchSys->constTaskData.lastAppID = Poketch_IncrementAppID(poketchSys->poketch);
            }

            poketchSys->appSkipTimer = 30;
            PoketchGraphics_StartTask(poketchSys->taskData, TASK_UPDATE_APP_COUNTER);
            break;
        }

        if (poketchSys->appSkipTimer) {
            poketchSys->appSkipTimer--;
        } else {
            PoketchGraphics_StartTask(poketchSys->taskData, TASK_UNLOAD_APP_COUNTER);
            PoketchSystem_ShutdownApp(poketchSys);
            poketchSys->subState = 3;
        }
        break;
    }
}

static void PoketchEvent_OnAppChange(PoketchSystem *poketchSys)
{
    switch (poketchSys->subState) {
    case 0: {
        poketchSys->appStarting = TRUE;
        enum PoketchAppID appID = Poketch_CurrentAppID(poketchSys->poketch);

        PoketchSystem_LoadApp(poketchSys, appID);
        PoketchSystem_InitApp(poketchSys, appID);

        poketchSys->subState++;
    } break;
    case 1:
        if (PoketchSystem_IsAppInitialized(poketchSys)) {
            PoketchGraphics_StartTask(poketchSys->taskData, TASK_REVEAL_SCREEN_2);
            poketchSys->subState++;
        }
        break;
    case 2:
        if (PoketchGraphics_TaskIsNotActive(poketchSys->taskData, TASK_REVEAL_SCREEN_2)) {
            poketchSys->appChanging = FALSE;
            poketchSys->appStarting = FALSE;
            PoketchSystem_SetState(poketchSys, POKETCH_SYSTEM_UPDATE);
        }
        break;
    }
}

static void PoketchEvent_OnShutdown(PoketchSystem *poketchSys)
{
    switch (poketchSys->subState) {
    case 0:
#ifdef SDK_PORT
        if (poketchSys->appPicker != NULL) {
            PoketchAppPicker_Free(poketchSys->appPicker);
            poketchSys->appPicker = NULL;
        }
#endif
        switch (poketchSys->appState) {
        case 1:
            poketchSys->subState = 1;
            break;
        case 2:
            PoketchSystem_ShutdownApp(poketchSys);
            poketchSys->subState = 2;
            break;
        case 3:
        case 0:
            poketchSys->subState = 2;
            break;
        }
        break;
    case 1:
        if (PoketchSystem_IsAppInitialized(poketchSys)) {
            PoketchSystem_ShutdownApp(poketchSys);
            poketchSys->subState = 2;
        }
        break;
    case 2:
        if (PoketchSystem_IsAppShutdown(poketchSys)) {
            PoketchGraphics_StartTask(poketchSys->taskData, TASK_FREE_TILEMAP);
            poketchSys->subState = 3;
        }
        break;
    case 3:
        if (PoketchGraphics_NoActiveTasks(poketchSys->taskData)) {
            PoketchSystem_UnloadApp(poketchSys);
            DisableTouchPad();
            PoketchSystem_SetState(poketchSys, POKETCH_SYSTEM_UNLOAD);
        }
        break;
    }
}

static void PoketchSystem_LoadApp(PoketchSystem *poketchSys, int appID)
{
    GF_ASSERT(appID >= 0 && appID < NELEMS(sAppOverlayIDs));

    if (poketchSys->loadedAppID == POKETCH_APPID_NONE) {
        for (int i = 0; i < NELEMS(sAppOverlayIDs); i++) {
            if (sAppOverlayIDs[i].appID == appID) {

                Overlay_LoadByID(sAppOverlayIDs[i].overlayID, OVERLAY_LOAD_ASYNC);
                poketchSys->loadedAppID = appID;
                poketchSys->loadedAppOverlayID = sAppOverlayIDs[i].overlayID;
                break;
            }
        }
    }

#ifdef SDK_PORT
    PoketchOverlayLoadFunctions[appID]();
#endif
}

static void PoketchSystem_UnloadApp(PoketchSystem *poketchSys)
{
    if (poketchSys->loadedAppID != POKETCH_APPID_NONE) {
        Overlay_UnloadByID(poketchSys->loadedAppOverlayID);
        poketchSys->loadedAppID = POKETCH_APPID_NONE;
    }
}

static void PoketchSystem_InitApp(PoketchSystem *poketchSys, u32)
{
    GF_ASSERT(poketchSys->appState == POKETCH_APP_STATE_NONE);

    poketchSys->currAppInit(&(poketchSys->appData), poketchSys, poketchSys->bgl, poketchSys->loadedAppID);
    poketchSys->appState = POKETCH_APP_STATE_INIT;
}

static BOOL PoketchSystem_IsAppInitialized(PoketchSystem *poketchSys)
{
    return poketchSys->appState == POKETCH_APP_STATE_UPDATE;
}

static void PoketchSystem_ShutdownApp(PoketchSystem *poketchSys)
{
    GF_ASSERT(poketchSys->appState == POKETCH_APP_STATE_UPDATE);

    poketchSys->currAppShutdown(poketchSys->appData);
    poketchSys->appState = POKETCH_APP_STATE_SHUTDOWN;
}

static BOOL PoketchSystem_IsAppShutdown(PoketchSystem *poketchSys)
{
    return poketchSys->appState == POKETCH_APP_STATE_NONE;
}

void PoketchSystem_SetAppFunctions(PoketchAppInitFunction appInit, PoketchAppShutdownFunction appShutdown)
{
    PoketchSystem *poketchSys = PoketchSystem_GetFromFieldSystem();

    poketchSys->currAppInit = appInit;
    poketchSys->currAppShutdown = appShutdown;
    poketchSys->currAppSave = NULL;
}

void PoketchSystem_NotifyAppLoaded(PoketchSystem *poketchSys)
{
    GF_ASSERT(poketchSys->appState == POKETCH_APP_STATE_INIT);
#ifdef SDK_PORT
    PoketchSystem_ResetMenuCursor(poketchSys);
#endif
    poketchSys->appState = POKETCH_APP_STATE_UPDATE;
}

void PoketchSystem_NotifyAppUnloaded(PoketchSystem *poketchSys)
{
    GF_ASSERT(poketchSys->appState == POKETCH_APP_STATE_SHUTDOWN);
    poketchSys->appState = POKETCH_APP_STATE_NONE;
}

void PoketchSystem_SetSaveFunction(PoketchAppSaveFunction saveFunction, void *saveData)
{
    PoketchSystem *poketchSys = PoketchSystem_GetFromFieldSystem();

    poketchSys->currAppSave = saveFunction;
    poketchSys->appSaveData = saveData;
}

static const TouchScreenHitTable sMainPoketchButtons[] = {
    [POKETCH_SYSTEM_MAIN_BUTTON_UP] = { POKETCH_BUTTON_TOP_MIN_Y, POKETCH_BUTTON_TOP_MAX_Y, POKETCH_BUTTON_TOP_MIN_X, POKETCH_BUTTON_TOP_MAX_X }, // Top button
    [POKETCH_SYSTEM_MAIN_BUTTON_DOWN] = { POKETCH_BUTTON_BOTTOM_MIN_Y, POKETCH_BUTTON_BOTTOM_MAX_Y, POKETCH_BUTTON_BOTTOM_MIN_X, POKETCH_BUTTON_BOTTOM_MAX_X }, // Bottom Button
    [POKETCH_SYSTEM_MAIN_BUTTON_SCREEN] = { POKETCH_SCREEN_MIN_Y, POKETCH_SCREEN_MAX_Y, POKETCH_SCREEN_MIN_X, POKETCH_SCREEN_MAX_X } // Screen
};

static BOOL PoketchSystem_ButtonInit(PoketchSystem *poketchSys)
{
    poketchSys->buttonManager = PoketchButtonManager_New(sMainPoketchButtons, NELEMS(sMainPoketchButtons), PoketchSystem_OnButtonEvent, poketchSys, HEAP_ID_POKETCH_MAIN);

    if (poketchSys->buttonManager != NULL) {
        PoketchButtonManager_SetButtonTimer(poketchSys->buttonManager, POKETCH_SYSTEM_MAIN_BUTTON_UP, 0, 7);
        poketchSys->nextBtnTask = POKETCH_EMPTY_TASK;
        poketchSys->lastBtnReleaseTask = POKETCH_EMPTY_TASK;
        return TRUE;
    }

    return FALSE;
}

static void PoketchSystem_ButtonShutdown(PoketchSystem *poketchSys)
{
    PoketchButtonManager_Free(poketchSys->buttonManager);
}

#ifdef SDK_PORT
static BOOL PoketchSystem_UsesPointer(const PoketchSystem *sys)
{
    switch (sys->loadedAppID) {
    case POKETCH_APPID_MEMOPAD:
    case POKETCH_APPID_MARKINGMAP:
    case POKETCH_APPID_FRIENDSHIPCHECKER:
    case POKETCH_APPID_DOTART:
    case POKETCH_APPID_ROULETTE:
        return TRUE;
    default:
        return FALSE;
    }
}

static void PoketchSystem_MovePointer(PoketchSystem *sys)
{
    BOOL grid = sys->loadedAppID == POKETCH_APPID_DOTART;
    u32 keys = grid ? gSystem.pressedKeysRepeatableRaw : gSystem.heldKeysRaw;
    int step = grid ? 8 : 2;
    int x = sys->menuX;
    int y = sys->menuY;

    if (keys & PAD_KEY_LEFT) {
        x -= step;
    }
    if (keys & PAD_KEY_RIGHT) {
        x += step;
    }
    if (keys & PAD_KEY_UP) {
        y -= step;
    }
    if (keys & PAD_KEY_DOWN) {
        y += step;
    }
    if (x >= POKETCH_SCREEN_MIN_X && x < POKETCH_SCREEN_MAX_X) {
        sys->menuX = x;
    }
    if (y >= POKETCH_SCREEN_MIN_Y && y < POKETCH_SCREEN_MAX_Y) {
        sys->menuY = y;
    }
    PoketchGraphics_SetMenuPointer(sys->taskData, sys->menuX, sys->menuY);
}

// Move along a row, or to the closest column in the next row.
static void PoketchSystem_MoveButtonFocus(PoketchSystem *sys, PoketchButtonManager *manager)
{
    const TouchScreenRect *current = &manager->hitTable[sys->menuButton];
    u32 keys = gSystem.pressedKeysRepeatableRaw;
    int best = 0x7fffffff;
    for (u32 i = 0; i < manager->numButtons; i++) {
        const TouchScreenRect *hit = &manager->hitTable[i];
        int dx = (hit->rect.left + hit->rect.right - current->rect.left - current->rect.right) / 2;
        int dy = (hit->rect.top + hit->rect.bottom - current->rect.top - current->rect.bottom) / 2;
        int score;
        if (dy >= -2 && dy <= 2) {
            if (!((dx < 0 && (keys & PAD_KEY_LEFT)) || (dx > 0 && (keys & PAD_KEY_RIGHT)))) {
                continue;
            }
            score = dx * dx;
        } else {
            if (!((dy < 0 && (keys & PAD_KEY_UP)) || (dy > 0 && (keys & PAD_KEY_DOWN)))) {
                continue;
            }
            score = (dy < 0 ? -dy : dy) * 256 + (dx < 0 ? -dx : dx);
        }
        if (score < best) {
            best = score;
            sys->menuButton = i;
        }
    }
}

static void PoketchSystem_UpdateMenuButtons(PoketchSystem *sys, PoketchButtonManager *manager)
{
    if (PoketchSystem_AppInputBlocked(sys)) {
        if (sys->menuAEvent == BUTTON_MANAGER_STATE_DRAGGING) {
            // Cancel a held button without firing its tap action on close.
            PoketchButtonManager_UpdateAt(manager, TRUE, FALSE, 0, 0);
        }
        return;
    }
    u32 x = sys->menuX, y = sys->menuY;
    if (sys->loadedAppID == POKETCH_APPID_STOPWATCH) {
        x = manager->hitTable[0].circle.x;
        y = manager->hitTable[0].circle.y;
    } else if (!PoketchSystem_UsesPointer(sys)) {
        if (!sys->menuAHeld && sys->menuAEvent == BUTTON_MANAGER_STATE_NULL) {
            PoketchSystem_MoveButtonFocus(sys, manager);
        }
        const TouchScreenRect *hit = &manager->hitTable[sys->menuButton];
        x = (hit->rect.left + hit->rect.right) / 2;
        y = (hit->rect.top + hit->rect.bottom) / 2;
        PoketchGraphics_SetMenuFocus(sys->taskData, hit->rect.left, y - 4, TRUE);
    }
    PoketchButtonManager_UpdateAt(manager, sys->menuAHeld, sys->menuAEvent == BUTTON_MANAGER_STATE_TOUCH, x, y);
}
#endif

static void PoketchSystem_ButtonUpdate(PoketchSystem *poketchSys)
{
    poketchSys->buttonState = BUTTON_MANAGER_STATE_NULL;
#ifdef SDK_PORT
    if (poketchSys->menuActive) {
        BOOL allowed = poketchSys->menuAppInputEnabled && PoketchSystem_IsReadyForMenu(poketchSys);
        BOOL down = (gSystem.heldKeysRaw & PAD_BUTTON_A) != 0;
        if (!allowed) {
            poketchSys->menuAWaitForRelease = TRUE;
            PoketchGraphics_SetMenuFocus(poketchSys->taskData, 0, 0, FALSE);
        } else if (PoketchSystem_UsesPointer(poketchSys)) {
            PoketchSystem_MovePointer(poketchSys);
        }
        if (!down) {
            poketchSys->menuAWaitForRelease = FALSE;
        }
        BOOL held = allowed && down && !poketchSys->menuAWaitForRelease;
        poketchSys->menuPressedKeys = allowed ? (gSystem.pressedKeysRaw & ~PAD_BUTTON_A) : 0;
        poketchSys->menuAEvent = BUTTON_MANAGER_STATE_NULL;
        poketchSys->menuATouchEvent = BUTTON_TOUCH_DOWN;
        if (held != poketchSys->menuAHeld) {
            poketchSys->menuAEvent = held ? BUTTON_MANAGER_STATE_TOUCH : (allowed ? BUTTON_MANAGER_STATE_TAP : BUTTON_MANAGER_STATE_DRAGGING);
            poketchSys->menuATouchEvent = held ? BUTTON_TOUCH_PRESSED : BUTTON_TOUCH_RELEASED;
            if (held) {
                poketchSys->menuPressedKeys |= PAD_BUTTON_A;
            }
            poketchSys->menuAHeld = held;
        }
        if (poketchSys->menuButtonTimer != 0 && --poketchSys->menuButtonTimer == 0) {
            // The release tasks restore the border button and play its click.
            PoketchGraphics_StartTask(poketchSys->taskData, poketchSys->buttonDir == BUTTON_UP ? TASK_UP_RELEASED : TASK_DOWN_RELEASED);
        }
        return;
    }
#endif
    PoketchButtonManager_Update(poketchSys->buttonManager);
}

static void PoketchSystem_OnButtonEvent(u32 buttonID, u32 buttonEvent, u32 touchEvent, void *system)
{
    PoketchSystem *poketchSys = (PoketchSystem *)system;

    if (PoketechSystem_IsRunningTask(poketchSys) == FALSE) {
        switch (touchEvent) {
        case BUTTON_TOUCH_PRESSED:
            poketchSys->touchingScreen = TRUE;
            break;
        case BUTTON_TOUCH_RELEASED:
            poketchSys->touchingScreen = FALSE;
            break;
        }
    } else {
        poketchSys->touchingScreen = FALSE;
    }

    if (buttonID == POKETCH_SYSTEM_MAIN_BUTTON_SCREEN) {
        if (PoketechSystem_IsRunningTask(poketchSys) && touchEvent == BUTTON_TOUCH_PRESSED) {
            Sound_PlayEffect(SEQ_SE_DP_BEEP_sseq);
        }
    } else {
        u32 taskId = POKETCH_EMPTY_TASK;

        switch (touchEvent) {
        case BUTTON_TOUCH_RELEASED:
            taskId = (buttonID == POKETCH_SYSTEM_MAIN_BUTTON_UP) ? TASK_UP_PRESSED : TASK_DOWN_PRESSED;
            break;
        case BUTTON_TOUCH_PRESSED:
            if (PoketechSystem_IsRunningTask(poketchSys) || poketchSys->appStarting) {
                taskId = (buttonID == POKETCH_SYSTEM_MAIN_BUTTON_UP) ? TASK_UP_HALF_PRESSED : TASK_DOWN_HALF_PRESSED;
                buttonEvent = BUTTON_MANAGER_STATE_NULL;
            } else {
                taskId = (buttonID == POKETCH_SYSTEM_MAIN_BUTTON_UP) ? TASK_UP_RELEASED : TASK_DOWN_RELEASED;
            }
            break;
        }

        if (poketchSys->nextBtnTask != POKETCH_EMPTY_TASK) {
            u32 tmpTaskId = taskId;

            taskId = poketchSys->nextBtnTask;
            poketchSys->nextBtnTask = tmpTaskId;
        }

        if (taskId != POKETCH_EMPTY_TASK) {
            if (PoketchSystem_StartTaskIfNotActive(poketchSys->taskData, taskId)) {
                if ((taskId == TASK_UP_HALF_PRESSED) || (taskId == TASK_UP_RELEASED) || (taskId == TASK_DOWN_HALF_PRESSED) || (taskId == TASK_DOWN_RELEASED)) {
                    poketchSys->lastBtnReleaseTask = taskId;
                }
            }
        }

        switch (buttonEvent) {
        case BUTTON_MANAGER_STATE_TIMER0:
            PoketchButtonManager_ResetButtonState(poketchSys->buttonManager, 0);
            break;
        case BUTTON_MANAGER_STATE_TAP:
            if (poketchSys->lastBtnReleaseTask == TASK_UP_HALF_PRESSED || poketchSys->lastBtnReleaseTask == TASK_DOWN_HALF_PRESSED) {
                buttonEvent = BUTTON_MANAGER_STATE_NULL;
            }
            break;
        case BUTTON_MANAGER_STATE_DRAGGING:
            if (poketchSys->lastBtnReleaseTask == TASK_UP_RELEASED || poketchSys->lastBtnReleaseTask == TASK_DOWN_RELEASED) {
                buttonEvent = BUTTON_MANAGER_STATE_TAP;
            }
            break;
        }

        poketchSys->buttonState = buttonEvent;
        poketchSys->buttonDir = (buttonID == POKETCH_SYSTEM_MAIN_BUTTON_UP) ? BUTTON_UP : BUTTON_DOWN;
    }
}

static BOOL PoketchSystem_StartTaskIfNotActive(PoketchGraphics_TaskData *taskData, u32 taskId)
{
    for (u32 i = 0; i < 6; i++) {
        if (PoketchGraphics_TaskIsNotActive(taskData, taskId) == FALSE) {
            return FALSE;
        }
    }

    PoketchGraphics_StartTask(taskData, taskId);
    return TRUE;
}

PoketchGraphics_TaskData *PoketchSystem_GetTaskData(void)
{
    PoketchSystem *poketchSys = PoketchSystem_GetFromFieldSystem();
    return poketchSys->taskData;
}

void PoketchSystem_PlaySoundEffect(u32 soundID)
{
    PoketchSystem *poketchSys = PoketchSystem_GetFromFieldSystem();

    if (!PoketchSystem_AppInputBlocked(poketchSys)) {
        Sound_PlayEffect(soundID);
    }
}

void PoketchSystem_PlayCry(u32 species, u32 form)
{
    PoketchSystem *poketchSys = PoketchSystem_GetFromFieldSystem();

    if (!PoketchSystem_AppInputBlocked(poketchSys)) {
        Sound_PlayPokemonCry(species, form);
    }
}

static inline BOOL PoketchSystem_InsideScreenBounds(u32 x, u32 y)
{
    if ((u32)(x - POKETCH_SCREEN_MIN_X) < (u32)(POKETCH_SCREEN_MAX_X - POKETCH_SCREEN_MIN_X) & (u32)(y - POKETCH_SCREEN_MIN_Y) < (u32)(POKETCH_SCREEN_MAX_Y - POKETCH_SCREEN_MIN_Y)) {
        return TRUE;
    }

    return FALSE;
}

BOOL PoketchSystem_AppInputBlocked(const PoketchSystem *sys)
{
#ifdef SDK_PORT
    if (sys->menuActive) {
        return !sys->menuAppInputEnabled || !PoketchSystem_IsReadyForMenu(sys);
    }
#endif
    return sys->appChanging || PoketechSystem_IsRunningTask(sys);
}

BOOL PoketchSystem_DisplayTapped(void)
{
#ifdef SDK_PORT
    PoketchSystem *sys = PoketchSystem_GetFromFieldSystem();
    if (sys->menuActive) {
        return sys->menuAEvent == BUTTON_MANAGER_STATE_TOUCH;
    }
#endif
    return TouchScreen_Tapped();
}

BOOL PoketchSystem_GetDisplayHeldCoords(u32 *x, u32 *y)
{
    PoketchSystem *sys = PoketchSystem_GetFromFieldSystem();
    if (PoketchSystem_AppInputBlocked(sys)) {
        return FALSE;
    }
#ifdef SDK_PORT
    if (sys->menuActive) {
        if (!PoketchSystem_UsesPointer(sys) || !sys->menuAHeld) {
            return FALSE;
        }
        *x = sys->menuX;
        *y = sys->menuY;
        return TRUE;
    }
#endif
    return TouchScreen_GetHoldState(x, y) && PoketchSystem_InsideScreenBounds(*x, *y);
}

BOOL PoketchSystem_GetDisplayTappedCoords(u32 *x, u32 *y)
{
    PoketchSystem *sys = PoketchSystem_GetFromFieldSystem();
#ifdef SDK_PORT
    if (sys->menuActive) {
        return sys->menuAEvent == BUTTON_MANAGER_STATE_TOUCH && PoketchSystem_GetDisplayHeldCoords(x, y);
    }
#endif
    return !PoketchSystem_AppInputBlocked(sys) && TouchScreen_GetTapState(x, y) && PoketchSystem_InsideScreenBounds(*x, *y);
}

BOOL PoketechSystem_IsRunningTask(const PoketchSystem *poketchSys)
{
    return FieldSystem_IsRunningTask(poketchSys->fieldSystem);
}

void PoketechSystem_UpdateButtonManager(PoketchSystem *poketchSys, PoketchButtonManager *buttonManager)
{
#ifdef SDK_PORT
    if (poketchSys->menuActive) {
        if (PoketchSystem_UsesPointer(poketchSys)
            || poketchSys->loadedAppID == POKETCH_APPID_MATCHUPCHECKER
            || poketchSys->loadedAppID == POKETCH_APPID_KITCHENTIMER
            || poketchSys->loadedAppID == POKETCH_APPID_ALARMCLOCK
            || poketchSys->loadedAppID == POKETCH_APPID_STOPWATCH) {
            PoketchSystem_UpdateMenuButtons(poketchSys, buttonManager);
        } else if (poketchSys->loadedAppID == POKETCH_APPID_PEDOMETER
            || poketchSys->loadedAppID == POKETCH_APPID_DIGITALWATCH
            || poketchSys->loadedAppID == POKETCH_APPID_ANALOGWATCH
            || poketchSys->loadedAppID == POKETCH_APPID_COUNTER) {
            if (poketchSys->menuAEvent != BUTTON_MANAGER_STATE_NULL) {
                buttonManager->callback(0, poketchSys->menuAEvent, poketchSys->menuATouchEvent, buttonManager->buttonCallbackData);
            }
        }
        return;
    }
#endif
    if (PoketechSystem_IsRunningTask(poketchSys) == FALSE && poketchSys->appChanging == FALSE) {
        PoketchButtonManager_Update(buttonManager);
    }
}

BOOL PoketchSystem_IsPlayerMoving(const PoketchSystem *poketchSys)
{
    return poketchSys->playerMoving;
}

BOOL PoketchSystem_PedometerUpdated(const PoketchSystem *poketchSys)
{
    return poketchSys->pedometerUpdated;
}

FieldSystem *PoketchSystem_GetFieldSystem(const PoketchSystem *poketchSys)
{
    return poketchSys->fieldSystem;
}

Poketch *PoketchSystem_GetPoketchData(const PoketchSystem *poketchSys)
{
    return poketchSys->poketch;
}

SaveData *PoketchSystem_GetSaveData(const PoketchSystem *poketchSys)
{
    return poketchSys->saveData;
}

int PoketchSystem_GetBorderColor(const PoketchSystem *poketchSys)
{
    TrainerInfo *trainerInfo = SaveData_GetTrainerInfo(poketchSys->saveData);

    if (TrainerInfo_Gender(trainerInfo) == GENDER_FEMALE) {
        return POKETCH_BORDER_PINK;
    } else {
        return POKETCH_BORDER_BLUE;
    }
}
