#ifndef POKEPLATINUM_PORT_GAMEPLAY_LEVEL_CAP_H
#define POKEPLATINUM_PORT_GAMEPLAY_LEVEL_CAP_H

#include <nitro/types.h>

// The top level of the next gym leader, then Cynthia's; MAX_POKEMON_LEVEL after the Hall of Fame.
u32 LevelCap_ForProgress(int badgeCount, BOOL gameCompleted);
// Expansion's GetSoftLevelCapExpValue with the given rules.
u32 LevelCap_ScaleExpWith(u8 expCap, BOOL boost, u32 cap, u32 level, u32 exp);

// With the gameplay config and the current save's progress.
u32 LevelCap_GetCurrent(void);
u32 LevelCap_ScaleExp(u32 level, u32 exp);
BOOL LevelCap_BlocksRareCandy(u32 level);

#endif
