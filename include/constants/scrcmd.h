#ifndef POKEPLATINUM_CONSTANTS_SCRCMD_H
#define POKEPLATINUM_CONSTANTS_SCRCMD_H

#include "constants/accessories.h"
#include "constants/menu.h"
#include "generated/backdrops.h"

#define BATTLEGROUND_TRAINER_NONE 0xFFF

#define BERRY_WATERING_START 0
#define BERRY_WATERING_END   1

#define LOCALID_CAMERA   0xF1
#define LOCALID_FOLLOWER 0xF2
#define LOCALID_PLAYER   0xFF

#define LIST_MENU_ENTRY_NO_ALT_TEXT 0xff

#define LIST_MENU_BUILDER_HEADER 0xfa

#define NO_EXIT_ON_B FALSE

#define NUM_MASSAGE_GIRL_ACCESSORIES (ACCESSORY_GLITTER_POWDER - ACCESSORY_PRETTY_DEWDROP + 1)

#define SAFARI_GAME_ACTIVE   0
#define SAFARI_GAME_INACTIVE 1

#define FIELD_MOVE_FUNC_CLEAR_ACTIVE 0
#define FIELD_MOVE_FUNC_SET_ACTIVE   1
#define FIELD_MOVE_FUNC_CHECK_ACTIVE 2

// Entries of scripts_legendaries.s (SCRIPT_ID_OFFSET_LEGENDARIES in script_manager.h)
#define SCRIPT_LEGENDARIES_MEMBER_CARD 10500
#define SCRIPT_LEGENDARIES_OAKS_LETTER 10501
#define SCRIPT_LEGENDARIES_AZURE_FLUTE 10502
#define SCRIPT_LEGENDARIES_BRAIN_GIFT  10503
#define SCRIPT_LEGENDARIES_OWED_GIFTS  10504
#define SCRIPT_LEGENDARIES_ROAMERS     10505
#define SCRIPT_LEGENDARIES_HIDDEN      10506
#define SCRIPT_LEGENDARIES_SLEEPER     10507 // port/gameplay/wild_scenes.h

// Entry of scripts_travellers.s (SCRIPT_ID_OFFSET_TRAVELLERS)
#define SCRIPT_TRAVELLERS_TALK 10550 // port/gameplay/travellers.h

// CheckLegendaryEvent (port/gameplay/legendaries.h)
#define LEGENDARY_EVENT_MEMBER_CARD     0
#define LEGENDARY_EVENT_OAKS_LETTER     1
#define LEGENDARY_EVENT_AZURE_FLUTE     2
#define LEGENDARY_EVENT_BRAIN_GIFT      3
#define LEGENDARY_EVENT_BRAIN_GIFT_HERE 4 // Only the facility the player is in
#define LEGENDARY_EVENT_ROAMERS         5

// GiveBrainGift
#define BRAIN_GIFT_TO_PARTY 0
#define BRAIN_GIFT_TO_PC    1
#define BRAIN_GIFT_NO_ROOM  2

// SendOutRoamers
#define ROAMERS_NONE   0
#define ROAMERS_BEASTS 1
#define ROAMERS_LATIS  2
#define ROAMERS_RETURN 3 // Only the ones defeated before

// FinishHiddenLegendaryBattle, FinishSleeperBattle
#define HIDDEN_LEGENDARY_LOST   0
#define HIDDEN_LEGENDARY_CAUGHT 1
#define HIDDEN_LEGENDARY_GONE   2
#define HIDDEN_LEGENDARY_STAYED 3 // The player ran

#endif // POKEPLATINUM_CONSTANTS_SCRCMD_H
