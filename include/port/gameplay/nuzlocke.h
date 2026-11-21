#ifndef POKEPLATINUM_PORT_GAMEPLAY_NUZLOCKE_H
#define POKEPLATINUM_PORT_GAMEPLAY_NUZLOCKE_H

#include <nitro/types.h>

#include "port/gameplay/run_config.h"

#include "field_battle_data_transfer.h"
#include "savedata.h"

// Nuzlocke rules for a run whose setup chose them (run_config.h). Everything here is a no-op
// for other saves and after the run failed.

// A box message ID that the PC shows from the Nuzlocke text bank instead.
#define NUZLOCKE_BOX_TEXT_DEAD 0x7F00

BOOL Nuzlocke_IsActive(void);
// The area of the player's location: its location name.
u32 Nuzlocke_CurrentArea(void);
enum RunAreaState Nuzlocke_CurrentAreaState(u16 *species);
// The current area's first encounter is still to come (and Poke Balls are in the bag).
BOOL Nuzlocke_CurrentAreaCounts(void);
// The same for the area of another map, e.g. a neighboring zone's grass in sight.
BOOL Nuzlocke_MapCounts(u32 mapHeaderID);
// Changes whenever an area closes or the first balls arrive, so overworld spawns can refresh.
u32 Nuzlocke_AreaVersion(void);
u32 Nuzlocke_DeadCount(void);

// Around each field battle (encounter.c).
void Nuzlocke_BattleStart(const FieldBattleDTO *dto);
void Nuzlocke_BattleEnd(const FieldBattleDTO *dto);
// In a used area's wild battle, balls can't be thrown.
BOOL Nuzlocke_BallsBlocked(void);

// Dupes clause for a wild slot about to be created; tries counts the rerolls so far.
BOOL Nuzlocke_ShouldRerollSpecies(u16 species, int tries);

// Around a script gift (Pokemon or egg): a gift in an open area is its catch, one in a used area
// is flagged ineligible and goes to the Graveyard.
void Nuzlocke_BeginGift(void);
void Nuzlocke_EndGift(void);

// Moves fainted and flagged party members to the Graveyard; at least one member stays.
void Nuzlocke_CheckParty(void);
BOOL Nuzlocke_IsDeadMon(u32 personality, u32 otID);

// Whiteout: the run fails, and the next blackout screen tells so first.
void Nuzlocke_OnBlackOut(void);
BOOL Nuzlocke_TakeFailedScreen(void);

#endif
