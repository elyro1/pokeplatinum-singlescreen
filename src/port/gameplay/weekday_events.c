#include "port/gameplay/weekday_events.h"

#include "port/gameplay/gameplay_config.h"

#include "generated/days_of_week.h"
#include "generated/map_headers.h"
#include "generated/ribbons.h"
#include "generated/vars_flags.h"

#include "field/field_system.h"
#include "overlay007/shop_menu.h"

#include "party.h"
#include "pokemon.h"
#include "ribbon.h"
#include "savedata.h"
#include "script_manager.h"

#define DAYS_PER_WEEK  7
#define MAX_SEAL_STOCK 64

u16 WeekdayEvents_NextOpenDay(u16 today, u8 doneMask)
{
    for (int i = 0; i < DAYS_PER_WEEK; i++) {
        u16 day = (today + i) % DAYS_PER_WEEK;
        if ((doneMask & (1 << day)) == 0) {
            return day;
        }
    }

    return today;
}

// Julia gives a different ribbon each day. If the lead has today's, she goes on to one it lacks.
static u16 RibbonDay(FieldSystem *fieldSystem, u16 today)
{
    static const u16 ribbons[DAYS_PER_WEEK] = {
        [DAY_OF_WEEK_SUNDAY] = RIBBON_SMILE,
        [DAY_OF_WEEK_MONDAY] = RIBBON_ALERT,
        [DAY_OF_WEEK_TUESDAY] = RIBBON_SHOCK,
        [DAY_OF_WEEK_WEDNESDAY] = RIBBON_DOWNCAST,
        [DAY_OF_WEEK_THURSDAY] = RIBBON_CARELESS,
        [DAY_OF_WEEK_FRIDAY] = RIBBON_RELAX,
        [DAY_OF_WEEK_SATURDAY] = RIBBON_SNOOZE,
    };
    Party *party = SaveData_GetParty(fieldSystem->saveData);
    int slot = FieldSystem_TryGetVar(fieldSystem, VAR_0x8002); // Set by her script before it asks for the day
    if (slot >= Party_GetCurrentCount(party)) {
        return today;
    }

    Pokemon *mon = Party_GetPokemonBySlotIndex(party, slot);
    u8 owned = 0;
    for (int day = 0; day < DAYS_PER_WEEK; day++) {
        if (Pokemon_GetValue(mon, Ribbon_GetData(ribbons[day], RIBBON_DATA_MON_DATA_PARAM), NULL)) {
            owned |= 1 << day;
        }
    }

    return WeekdayEvents_NextOpenDay(today, owned);
}

u16 WeekdayEvents_GetDay(FieldSystem *fieldSystem, u16 today)
{
    if (!GameplayConfig_Get()->weekdayEventsAnyDay || today >= DAYS_PER_WEEK) {
        return today;
    }

    switch (fieldSystem->location->mapHeaderID) {
    case MAP_HEADER_VALLEY_WINDWORKS_OUTSIDE:
        return DAY_OF_WEEK_FRIDAY; // Drifloon
    case MAP_HEADER_SURVIVAL_AREA:
        return DAY_OF_WEEK_SUNDAY; // The rival battles on weekends
    case MAP_HEADER_SUNYSHORE_CITY_NORTHEAST_HOUSE:
        return RibbonDay(fieldSystem, today);
    default:
        return today;
    }
}

const u16 *WeekdayEvents_GetSealStock(const u16 *const *dailyStocks, int days)
{
    static u16 stock[MAX_SEAL_STOCK + 1];
    int count = 0;

    if (!GameplayConfig_Get()->weekdayEventsAnyDay) {
        return NULL;
    }

    // Insert in ID order, which keeps each kind of seal together.
    for (int day = 0; day < days; day++) {
        for (const u16 *seal = dailyStocks[day]; *seal != SHOP_ITEM_END && count < MAX_SEAL_STOCK; seal++) {
            int slot = count;
            while (slot > 0 && stock[slot - 1] > *seal) {
                stock[slot] = stock[slot - 1];
                slot--;
            }
            stock[slot] = *seal;
            count++;
        }
    }

    stock[count] = SHOP_ITEM_END;
    return stock;
}
