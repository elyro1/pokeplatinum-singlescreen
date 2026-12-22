#ifndef POKEPLATINUM_PORT_GAMEPLAY_WEEKDAY_EVENTS_H
#define POKEPLATINUM_PORT_GAMEPLAY_WEEKDAY_EVENTS_H

#include <nitro/types.h>

#include "field/field_system_decl.h"

// weekdayEventsAnyDay: the day GetDayOfWeek reports to the map scripts that run an event on certain
// weekdays only. Daily flags still limit each event to once a day.
u16 WeekdayEvents_GetDay(FieldSystem *fieldSystem, u16 today);
// The seals of all seven daily stocks as one SHOP_ITEM_END-terminated list; NULL when the option is off.
const u16 *WeekdayEvents_GetSealStock(const u16 *const *dailyStocks, int days);

// Today, else the next day whose bit in doneMask is clear; today when all seven are done.
u16 WeekdayEvents_NextOpenDay(u16 today, u8 doneMask);

#endif
