#ifndef POKEPLATINUM_PORT_WILD_HERDS_H
#define POKEPLATINUM_PORT_WILD_HERDS_H

#include <nitro/types.h>

// Where herds of visible wild Pokémon are (the Living world setting). The world is divided into
// cells, and the world seed, the cell and the time decide what lives there: a herd is still in its
// place when the player comes back, until the next time block. Individuals are rolled as usual.
#define WILD_HERD_CELL_TILES 16
#define WILD_HERD_MIN        3
#define WILD_HERD_MAX        5
#define WILD_HERD_HOME_TRIES 32

// Two-hour blocks, whose edges include the hours at which the encounter tables change.
int WildHerd_TimeBlock(int day, int hour);
// A herd's identity, or 0 when the cell has none now. map tells apart maps with coordinates of their own.
u32 WildHerd_Key(u32 seed, int map, int cellX, int cellZ, int timeBlock);
int WildHerd_Size(u32 key, int limit);
BOOL WildHerd_Drinks(u32 key); // found at the water's edge if there is any
int WildHerd_SleepRoll(u32 key); // 0 to 99, for WildBehavior_IsBedtime: a herd keeps the same hours
// The tiles of the cell to try as its home, in order.
void WildHerd_HomeTile(u32 key, int cellX, int cellZ, int attempt, int *x, int *z);
// Picks from the zone's species by their odds. The leader may be an evolved form from the same table.
BOOL WildHerd_ChooseSpecies(u32 key, const u16 *species, const u8 *odds, int count, u16 *leader, u16 *member);

// For members of an existing herd. Only the original leader can be a parent.
BOOL WildHerd_IsYoung(int leader, int member);
// Higher is better. The parent stays close and screens the young from danger.
int WildHerd_ProtectionScore(BOOL parent, int separation, int dangerDistance);

#endif
