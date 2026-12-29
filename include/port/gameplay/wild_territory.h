#ifndef POKEPLATINUM_PORT_WILD_TERRITORY_H
#define POKEPLATINUM_PORT_WILD_TERRITORY_H

#include "port/gameplay/wild_activity.h"

typedef struct WildTerritory {
    s16 left, top, right, bottom;
    u8 corner;
    s8 turn; // Clockwise or anticlockwise, zero without a patrol.
} WildTerritory;

typedef BOOL (*WildTerritoryTile)(void *user, int x, int z);

int WildTerritory_Radius(int species);
WildTerritory WildTerritory_Plan(int x, int z, int radius, u32 personality, WildTerritoryTile open, void *user);
BOOL WildTerritory_Contains(const WildTerritory *area, int x, int z);
void WildTerritory_Target(const WildTerritory *area, int *x, int *z);
void WildTerritory_Advance(WildTerritory *area);
enum WildActivityKind WildTerritory_Challenge(int guard, int visitor, int guardLevel, int visitorLevel, BOOL sameHerd);

#endif
