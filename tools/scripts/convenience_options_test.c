// Checks multipleRegisteredItems, weekdayEventsAnyDay and betterMunchlaxOdds for test_convenience_options.py.
#include <assert.h>
#include <stdio.h>
#include <string.h>

// Included for its static encounter group roll.
#include "../../src/overlay005/honey_tree.c"

#include "data/mart_items.h"
#include "generated/days_of_week.h"
#include "generated/items.h"
#include "overlay007/shop_menu.h"
#include "port/gameplay/registered_items.h"
#include "port/gameplay/run_config.h"
#include "port/gameplay/weekday_events.h"

#include "bag.h"

static Bag sBag;
static u16 sMissingItem;
static u16 sRoll;
static RunConfig sTestRun;

u32 Bag_GetRegisteredItem(const Bag *bag)
{
    return bag->registeredItem;
}

void Bag_RegisterItem(Bag *bag, u32 item)
{
    bag->registeredItem = item;
}

u16 Bag_GetItemQuantity(Bag *bag, u16 item, enum HeapID heapID)
{
    return item != sMissingItem;
}

BOOL RunConfig_IsActive(void)
{
    return TRUE;
}

RunConfig *RunConfig_Get(void)
{
    return &sTestRun;
}

u16 LCRNG_Next(void)
{
    return sRoll;
}

void ErrorHandling_AssertFail(void)
{
    assert(FALSE);
}

static void TestRegisteredItems(void)
{
    GameplayConfig *config = GameplayConfig_Get();
    u16 items[REGISTERED_ITEMS_MAX];

    // One item at a time, as in the original.
    config->multipleRegisteredItems = FALSE;
    assert(RegisteredItems_Get(&sBag, items) == 0 && !RegisteredItems_Contains(&sBag, ITEM_NONE));
    RegisteredItems_Add(&sBag, ITEM_BICYCLE);
    RegisteredItems_Add(&sBag, ITEM_OLD_ROD);
    assert(RegisteredItems_Get(&sBag, items) == 1 && items[0] == ITEM_OLD_ROD && sTestRun.registeredItemCount == 0);
    RegisteredItems_Remove(&sBag, ITEM_OLD_ROD);
    assert(RegisteredItems_Get(&sBag, items) == 0);

    config->multipleRegisteredItems = TRUE;
    RegisteredItems_Add(&sBag, ITEM_BICYCLE);
    RegisteredItems_Add(&sBag, ITEM_OLD_ROD);
    RegisteredItems_Add(&sBag, ITEM_OLD_ROD);
    RegisteredItems_Add(&sBag, ITEM_BICYCLE);
    RegisteredItems_Add(&sBag, ITEM_TOWN_MAP);
    assert(RegisteredItems_Get(&sBag, items) == 3);
    assert(items[0] == ITEM_BICYCLE && items[1] == ITEM_OLD_ROD && items[2] == ITEM_TOWN_MAP);
    // An item no longer in the bag isn't offered.
    sMissingItem = ITEM_OLD_ROD;
    assert(RegisteredItems_Get(&sBag, items) == 2 && items[1] == ITEM_TOWN_MAP);
    sMissingItem = ITEM_NONE;
    // Removing the first one moves the next into the save.
    RegisteredItems_Remove(&sBag, ITEM_BICYCLE);
    assert(sBag.registeredItem == ITEM_OLD_ROD && sTestRun.registeredItemCount == 1);
    assert(!RegisteredItems_Contains(&sBag, ITEM_BICYCLE) && RegisteredItems_Contains(&sBag, ITEM_TOWN_MAP));
    // Turned off, only the save's own item is left; back on, the others return.
    config->multipleRegisteredItems = FALSE;
    assert(RegisteredItems_Get(&sBag, items) == 1 && !RegisteredItems_Contains(&sBag, ITEM_TOWN_MAP));
    config->multipleRegisteredItems = TRUE;
    RegisteredItems_Remove(&sBag, ITEM_TOWN_MAP);
    RegisteredItems_Remove(&sBag, ITEM_OLD_ROD);
    assert(RegisteredItems_Get(&sBag, items) == 0);
    // The list never overflows.
    for (int i = 1; i < 100; i++) {
        RegisteredItems_Add(&sBag, i);
    }
    assert(RegisteredItems_Get(&sBag, items) == REGISTERED_ITEMS_MAX);
}

static void TestWeekdays(void)
{
    int days = NELEMS(SunyshoreMarketDailyStocks);
    GameplayConfig_Get()->weekdayEventsAnyDay = FALSE;
    assert(WeekdayEvents_GetSealStock(SunyshoreMarketDailyStocks, days) == NULL);
    GameplayConfig_Get()->weekdayEventsAnyDay = TRUE;

    // Every seal of the week, once and in order.
    const u16 *stock = WeekdayEvents_GetSealStock(SunyshoreMarketDailyStocks, days);
    int count = 0, expected = 0;
    for (; stock[count] != SHOP_ITEM_END; count++) {
        assert(count == 0 || stock[count] > stock[count - 1]);
    }
    for (int day = 0; day < days; day++) {
        for (const u16 *seal = SunyshoreMarketDailyStocks[day]; *seal != SHOP_ITEM_END; seal++, expected++) {
            BOOL found = FALSE;
            for (int i = 0; i < count; i++) {
                found |= stock[i] == *seal;
            }
            assert(found);
        }
    }
    assert(count == expected && count < MAX_SHOP_ITEMS);

    assert(WeekdayEvents_NextOpenDay(DAY_OF_WEEK_MONDAY, 0) == DAY_OF_WEEK_MONDAY);
    assert(WeekdayEvents_NextOpenDay(DAY_OF_WEEK_SATURDAY, 1 << DAY_OF_WEEK_SATURDAY) == DAY_OF_WEEK_SUNDAY);
    assert(WeekdayEvents_NextOpenDay(DAY_OF_WEEK_MONDAY, 0x7F & ~(1 << DAY_OF_WEEK_SUNDAY)) == DAY_OF_WEEK_SUNDAY);
    assert(WeekdayEvents_NextOpenDay(DAY_OF_WEEK_MONDAY, 0x7F) == DAY_OF_WEEK_MONDAY);
}

static void CheckTree(BOOL better, BOOL munchlaxTree, int none, int a, int b, int c)
{
    int counts[256] = { 0 };
    GameplayConfig_Get()->betterMunchlaxOdds = better;
    for (int roll = 0; roll < 100; roll++) {
        // LCRNG_RandMod divides the random number's range into equal parts.
        sRoll = (u16)(roll * (0xFFFF / 100 + 1));
        u8 group;
        GetTreeEncounterGroup(munchlaxTree, &group);
        counts[group]++;
    }
    assert(counts[TREE_GROUP_NO_ENCOUNTER] == none && counts[TREE_GROUP_A] == a);
    assert(counts[TREE_GROUP_B] == b && counts[TREE_GROUP_C] == c);
}

int main(void)
{
    GameplayConfig_Init();
    TestRegisteredItems();
    TestWeekdays();
    CheckTree(FALSE, TRUE, 9, 20, 70, 1);
    CheckTree(FALSE, FALSE, 10, 70, 20, 0);
    CheckTree(TRUE, TRUE, 9, 20, 56, 15);
    CheckTree(TRUE, FALSE, 10, 65, 20, 5);
    puts("Registered items, weekday events and honey tree odds checks passed.");
    return 0;
}
