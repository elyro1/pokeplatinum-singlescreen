#ifndef POKEPLATINUM_PORT_BATTLE_MENU_H
#define POKEPLATINUM_PORT_BATTLE_MENU_H

#include "bg_window.h"

void BattleMenu_Begin(u32 backgroundMask);
void BattleMenu_End(void);
void BattleMenu_ScrollButton(Window *window, u8 direction, u8 distance);

#endif // POKEPLATINUM_PORT_BATTLE_MENU_H
