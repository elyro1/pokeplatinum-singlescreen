#ifndef POKEPLATINUM_PORT_TOWN_NIGHTS_H
#define POKEPLATINUM_PORT_TOWN_NIGHTS_H

#include <nitro/types.h>

#include "constants/map_object.h"

#include "field/field_system_decl.h"

#include "map_object.h"

// The Towns sleep at night setting: townspeople who only talk go home in the evening and are back in the
// morning (docs/living_world.md). Who and when is a matter of the clock alone; nothing is saved.

// Rules. Day is any running number of the date, minute that of the day.
BOOL TownNights_IsListed(int map, int localID);
BOOL TownNights_IsHome(int map, int localID, int day, int minute);
// Whether the people living at this tile have put out their lights.
BOOL TownNights_IsHouseDark(int x, int z, int day, int minute);

// Whether this event of the loaded map or its neighbors should not become an object now.
BOOL TownNights_StaysHome(FieldSystem *field, const ObjectEvent *event);
BOOL TownNights_IsHouseDarkNow(FieldSystem *field, int x, int z);
// The field was entered behind a black screen: everyone takes their place at once.
void TownNights_Arrive(void);
// Afterwards, people only come and go where the player can't see it.
void TownNights_Update(FieldSystem *field);

#endif
