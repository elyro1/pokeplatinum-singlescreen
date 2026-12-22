#ifndef POKEPLATINUM_PORT_BATTLE_MENU_WIDE_H
#define POKEPLATINUM_PORT_BATTLE_MENU_WIDE_H

#include "battle/cursor_renderer.h"

#include "bg_window.h"
#include "sprite_system.h"

// The battle's Pokémon and Bag menus across the whole single-screen view
// (General/WidescreenBattleMenus).
//
// The menus keep drawing their native 32-column tilemaps. Every frame those are copied
// to 64-column screens with extra columns inserted where a screen has room for them, so
// cards and buttons widen while their text and icons move along unscaled. Sprites are
// moved the same way, only while they are drawn.

enum BattleMenuWideKind {
    BATTLE_MENU_WIDE_PARTY = 0,
    BATTLE_MENU_WIDE_BAG,
};

// After the menu's BG layers are set up. Does nothing with the setting off or outside
// the single-screen layout; the other functions then leave the menu native too.
void BattleMenuWide_Begin(BgConfig *bgConfig, enum BattleMenuWideKind kind);
void BattleMenuWide_End(void);
// screen is the menu's BattlePartyScreen or BattleBagScreen.
void BattleMenuWide_SetScreen(int screen);
BOOL BattleMenuWide_IsActive(void);
// Draws a party card's text `up` dots higher from the next VBlank on, along with its button.
void BattleMenuWide_SetPressedCard(const Window *window, int up);
// In VBlank, after the scheduled BG updates.
void BattleMenuWide_Update(void);
void BattleMenuWide_DrawSprites(SpriteManager *spriteMan, ManagedSprite *const *sprites, int count, CursorRenderer *cursor, ManagedSprite *indicator);

#endif // POKEPLATINUM_PORT_BATTLE_MENU_WIDE_H
