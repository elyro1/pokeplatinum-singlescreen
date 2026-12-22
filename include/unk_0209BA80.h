#ifndef POKEPLATINUM_UNK_0209BA80_H
#define POKEPLATINUM_UNK_0209BA80_H

#include "struct_defs/battle_tower.h"

#include "overlay104/wfc_facility_selector.h"

// The first and last command of each screen. They share a table, but not a context.
#define FRONTIER_LINK_FACTORY         22, 28
#define FRONTIER_LINK_FACTORY_APP     29, 32
#define FRONTIER_LINK_HALL            33, 38
#define FRONTIER_LINK_HALL_APP        39, 41
#define FRONTIER_LINK_CASTLE          42, 48
#define FRONTIER_LINK_CASTLE_SELF     49, 52
#define FRONTIER_LINK_CASTLE_OPPONENT 53, 56
#define FRONTIER_LINK_SELECTOR        57, 61
#define FRONTIER_LINK_TOWER           62, 64
#define FRONTIER_LINK_ARCADE          65, 70
#define FRONTIER_LINK_ARCADE_APP      71, 73

void FrontierLink_Init(void *context, int firstCmd, int lastCmd);
BOOL BattleTower_SendTrainerIDListCmd(BattleTower *battleTower);
BOOL WFCFacilitySelector_SendFacilityAndLatestStreak(WFCFacilitySelector *selector);
BOOL WFCFacilitySelector_SendDidDropOutCmd(WFCFacilitySelector *selector, u16 didDropOut);
BOOL WFCFacilitySelector_SendSelectedMons(WFCFacilitySelector *selector, u16 selectedSlot1, u16 selectedSlot2);
BOOL WFCFacilitySelector_SendStreakDeletionChoice(WFCFacilitySelector *selector, u16 streakDeletionChoice);
BOOL WFCFacilitySelector_SendPlayAgainChoice(WFCFacilitySelector *selector, u16 notPlayingAgain);

#endif // POKEPLATINUM_UNK_0209BA80_H
