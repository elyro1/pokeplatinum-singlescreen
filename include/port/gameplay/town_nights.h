#ifndef POKEPLATINUM_PORT_TOWN_NIGHTS_H
#define POKEPLATINUM_PORT_TOWN_NIGHTS_H

#include <nitro/types.h>

#include "constants/map_object.h"

#include "field/field_system_decl.h"

#include "map_object.h"

// Townspeople who only talk go home in the evening and are back in the morning (Towns sleep at night), and meet
// elsewhere in town before and after the day (Townspeople walk about); see docs/living_world.md. Who, when
// and where is a matter of the clock alone; nothing is saved. When it rains they hurry home (Moving weather).

// Rules. Day is any running number of the date, minute that of the day.
BOOL TownNights_CanSocialize(int map, int localID);
BOOL TownNights_IsListed(int map, int localID);
BOOL TownNights_IsHome(int map, int localID, int day, int minute);

enum TownPlaceKind {
    TOWN_PLACE_USUAL, // Where the game has them; x, z and dir are not set by TownNights_GetPlace.
    TOWN_PLACE_SPOT,
    TOWN_PLACE_HOME, // The door
};

typedef struct TownPlace {
    enum TownPlaceKind kind;
    u16 x, z;
    u8 dir; // DIR_*, or one more to look around
} TownPlace;

// Where somebody who isn't at home is.
TownPlace TownNights_GetPlace(int map, int localID, int day, int minute, BOOL social);
// Whether the people living at this tile have put out their lights.
BOOL TownNights_IsHouseDark(int x, int z, int day, int minute);

// Whether this event of the loaded map or its neighbors should not become an object now.
BOOL TownNights_StaysHome(FieldSystem *field, const ObjectEvent *event);
BOOL TownNights_IsHouseDarkNow(FieldSystem *field, int x, int z);
// The field was entered behind a black screen: everyone takes their place at once.
void TownNights_Arrive(void);
// Afterwards they walk, or come and go where the player can't see it.
void TownNights_Update(FieldSystem *field);

#endif
