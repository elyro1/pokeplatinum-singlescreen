#include "port/gameplay/registered_items.h"

#include "constants/field_base_tiles.h"
#include "constants/heap.h"
#include "constants/menu.h"
#include "generated/items.h"

#include "field/field_system.h"
#include "port/gameplay/gameplay_config.h"
#include "port/gameplay/run_config.h"

#include "bg_window.h"
#include "field_task.h"
#include "font.h"
#include "heap.h"
#include "item.h"
#include "list_menu.h"
#include "map_object.h"
#include "render_window.h"
#include "savedata.h"
#include "sound_playback.h"
#include "string_gf.h"
#include "string_list.h"
#include "system.h"

#include <string.h>

// The first item stays in the bag as on DS; the others live in the run file, which keeps the
// save's layout. Without the option only the first one counts.

#define MENU_ROWS  8
#define MENU_WIDTH 13

typedef struct {
    int state;
    int count;
    u16 items[REGISTERED_ITEMS_MAX];
    StringList choices[REGISTERED_ITEMS_MAX];
    Window window;
    ListMenu *listMenu;
    u16 cursorPos;
} ItemMenu;

static u16 sPicked;

static BOOL Extras_Enabled(void)
{
    return GameplayConfig_Get()->multipleRegisteredItems && RunConfig_IsActive();
}

static int Extras_Find(const RunConfig *run, u16 item)
{
    for (int i = 0; i < run->registeredItemCount; i++) {
        if (run->registeredItems[i] == item) {
            return i;
        }
    }
    return -1;
}

static void Extras_Remove(RunConfig *run, int index)
{
    run->registeredItemCount--;
    for (int i = index; i < run->registeredItemCount; i++) {
        run->registeredItems[i] = run->registeredItems[i + 1];
    }
}

int RegisteredItems_Get(Bag *bag, u16 *items)
{
    int count = 0;
    u16 first = Bag_GetRegisteredItem(bag);

    if (first != ITEM_NONE) {
        items[count++] = first;
    }
    if (Extras_Enabled()) {
        const RunConfig *run = RunConfig_Get();
        for (int i = 0; i < run->registeredItemCount; i++) {
            // The run file can be edited or belong to another copy of the save.
            u16 item = run->registeredItems[i];
            if (item != first && Bag_GetItemQuantity(bag, item, HEAP_ID_FIELD2) != 0) {
                items[count++] = item;
            }
        }
    }
    return count;
}

BOOL RegisteredItems_Contains(const Bag *bag, u16 item)
{
    return item != ITEM_NONE && (Bag_GetRegisteredItem(bag) == item || (Extras_Enabled() && Extras_Find(RunConfig_Get(), item) >= 0));
}

void RegisteredItems_Add(Bag *bag, u16 item)
{
    if (!Extras_Enabled() || Bag_GetRegisteredItem(bag) == ITEM_NONE) {
        Bag_RegisterItem(bag, item);
        return;
    }

    RunConfig *run = RunConfig_Get();
    if (!RegisteredItems_Contains(bag, item) && run->registeredItemCount < REGISTERED_ITEMS_EXTRA_MAX) {
        run->registeredItems[run->registeredItemCount++] = item;
    }
}

void RegisteredItems_Remove(Bag *bag, u16 item)
{
    RunConfig *run = RunConfig_Get();

    if (Extras_Enabled()) {
        int index = Extras_Find(run, item);
        if (index >= 0) {
            Extras_Remove(run, index);
        }
    }
    if (Bag_GetRegisteredItem(bag) == item) {
        Bag_RegisterItem(bag, ITEM_NONE);
        if (Extras_Enabled() && run->registeredItemCount > 0) {
            Bag_RegisterItem(bag, run->registeredItems[0]);
            Extras_Remove(run, 0);
        }
    }
}

u16 RegisteredItems_TakePicked(void)
{
    u16 item = sPicked;
    sPicked = ITEM_NONE;
    return item;
}

static void ItemMenu_Open(ItemMenu *menu, FieldSystem *fieldSystem)
{
    int rows = menu->count < MENU_ROWS ? menu->count : MENU_ROWS;

    for (int i = 0; i < menu->count; i++) {
        String *name = String_Init(32, HEAP_ID_FIELD2);
        Item_LoadName(name, menu->items[i], HEAP_ID_FIELD2);
        menu->choices[i].entry = name;
        menu->choices[i].index = menu->items[i];
    }

    Window_Add(fieldSystem->bgConfig, &menu->window, BG_LAYER_MAIN_3, 31 - MENU_WIDTH, 1, MENU_WIDTH, rows * 2, 13, 1);
    LoadStandardWindowGraphics(fieldSystem->bgConfig, BG_LAYER_MAIN_3, BASE_TILE_STANDARD_WINDOW_FRAME, 11, STANDARD_WINDOW_SYSTEM, HEAP_ID_FIELD2);
    Window_DrawStandardFrame(&menu->window, TRUE, BASE_TILE_STANDARD_WINDOW_FRAME, 11);

    ListMenuTemplate template = {
        .choices = menu->choices,
        .window = &menu->window,
        .count = menu->count,
        .maxDisplay = rows,
        .headerXOffset = 1,
        .textXOffset = 12,
        .cursorXOffset = 2,
        .yOffset = 1,
        .textColorFg = 1,
        .textColorBg = 15,
        .textColorShadow = 2,
        .pagerMode = PAGER_MODE_LEFT_RIGHT_PAD,
        .fontID = FONT_SYSTEM,
    };
    menu->listMenu = ListMenu_New(&template, 0, 0, HEAP_ID_FIELD2);
    Window_CopyToVRAM(&menu->window);
}

static void ItemMenu_Close(ItemMenu *menu)
{
    ListMenu_Free(menu->listMenu, NULL, NULL);
    Window_EraseStandardFrame(&menu->window, FALSE);
    Window_Remove(&menu->window);
    for (int i = 0; i < menu->count; i++) {
        String_Free(menu->choices[i].entry);
    }
}

static BOOL ItemMenu_Task(FieldTask *task)
{
    FieldSystem *fieldSystem = FieldTask_GetFieldSystem(task);
    ItemMenu *menu = FieldTask_GetEnv(task);

    if (menu->state == 0) {
        MapObjectMan_PauseAllMovement(fieldSystem->mapObjMan);
        Sound_PlayEffect(SEQ_SE_DP_WIN_OPEN_sseq);
        ItemMenu_Open(menu, fieldSystem);
        menu->state++;
        return FALSE;
    }

    list_index_t input = ListMenu_ProcessInput(menu->listMenu);
    u16 oldPos = menu->cursorPos;
    ListMenu_CalcTrueCursorPos(menu->listMenu, &menu->cursorPos);
    if (oldPos != menu->cursorPos) {
        Sound_PlayEffect(SE_CONFIRM_sseq_3);
    }
    // Y closes the menu it opened.
    if (input == MENU_NOTHING_CHOSEN && JOY_NEW(PAD_BUTTON_Y)) {
        input = MENU_CANCEL;
    }
    if (input == MENU_NOTHING_CHOSEN) {
        return FALSE;
    }

    Sound_PlayEffect(SE_CONFIRM_sseq_3);
    if (input != MENU_CANCEL) {
        // Items start their own field task, so the field uses this one once the menu's is gone.
        sPicked = input;
    }
    ItemMenu_Close(menu);
    MapObjectMan_UnpauseAllMovement(fieldSystem->mapObjMan);
    Heap_Free(menu);
    return TRUE;
}

BOOL RegisteredItems_TryOpenMenu(FieldSystem *fieldSystem)
{
    u16 items[REGISTERED_ITEMS_MAX];
    int count = RegisteredItems_Get(SaveData_GetBag(fieldSystem->saveData), items);

    if (count < 2) {
        return FALSE;
    }

    ItemMenu *menu = Heap_Alloc(HEAP_ID_FIELD2, sizeof(ItemMenu));
    memset(menu, 0, sizeof(ItemMenu));
    menu->count = count;
    memcpy(menu->items, items, sizeof(items));
    FieldSystem_CreateTask(fieldSystem, ItemMenu_Task, menu);
    return TRUE;
}
