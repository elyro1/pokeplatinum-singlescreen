#ifndef POKEPLATINUM_PORT_BATTLE_LINK_CHECKS_H
#define POKEPLATINUM_PORT_BATTLE_LINK_CHECKS_H

#include "struct_decls/battle_system.h"
#include "struct_defs/battler_data.h"

// A battle message from another game: its size, and who it is for.
BOOL BattleLink_IsValidMessage(BattleSystem *battleSys, const u8 *message, int size);

// The display command a battler is about to run, with the fields that select memory or graphics.
BOOL BattleLink_IsValidCommand(BattleSystem *battleSys, BattlerData *battlerData);

// Commands that still run: a repeat before the first has finished would share its graphics and tasks.
void BattleLink_ResetCommands(void);
void BattleLink_StartCommand(int battler, int command);
void BattleLink_FinishCommand(int battler, int command);
BOOL BattleLink_HasFadedOut(void);

// A choice (1 to max, or cancel) that the battler's player sent. An unknown one ends a link battle.
BOOL BattleLink_IsValidInput(BattleSystem *battleSys, int battler, int max, BOOL canCancel);

#endif // POKEPLATINUM_PORT_BATTLE_LINK_CHECKS_H
