#ifndef POKEPLATINUM_PORT_TRAVELLER_BATTLES_H
#define POKEPLATINUM_PORT_TRAVELLER_BATTLES_H

#include <nitro/types.h>

#include "constants/heap.h"
#include "generated/trainer_message_types.h"

#include "struct_defs/trainer.h"

#include "field/field_system_decl.h"

#include "party.h"
#include "string_gf.h"
#include "string_template.h"

// The Traveller battles setting: some of the travellers ask for a battle (docs/living_world.md). Who they are and what
// they bring is in traveller_cast.h; travellers.c knows where they are.

// Trainer IDs past the game's own list, which has no data, name or messages for them: trainer_data.c asks here instead.
#define TRAVELLER_TRAINER_ID_START 1400

enum TravellerWish {
    TRAVELLER_WANTS_NOTHING,
    TRAVELLER_WANTS_BATTLE,
    TRAVELLER_HAS_BATTLED, // Today, and lost
};

// roll is the trip's
enum TravellerWish TravellerBattles_Wish(FieldSystem *field, int person, u32 roll);
// The Pokemon that walks along, at the stage it has now
u16 TravellerBattles_PartnerSpecies(FieldSystem *field, int person, u32 roll);
// Gets their team ready and returns the trainer ID. defeatMessage is what they say when they lose, from the
// travellers' text bank.
u16 TravellerBattles_Prepare(FieldSystem *field, int person, u32 roll, u16 defeatMessage);
// The player won. Returns an item they give, or ITEM_NONE.
u16 TravellerBattles_Won(FieldSystem *field);
void TravellerBattles_SetName(StringTemplate *names, int index, int person);

BOOL TravellerBattles_IsVirtual(int trainerID);
void TravellerBattles_Load(int trainerID, Trainer *trainer);
// As TrainerMonBase, for code that reads the archive's format (the prize money)
void TravellerBattles_LoadParty(void *party);
void TravellerBattles_BuildParty(Party *party, enum HeapID heapID);
String *TravellerBattles_NewName(int trainerID, enum HeapID heapID);
BOOL TravellerBattles_HasMessage(enum TrainerMessageType type);
void TravellerBattles_LoadMessage(enum TrainerMessageType type, String *string, enum HeapID heapID);

#endif // POKEPLATINUM_PORT_TRAVELLER_BATTLES_H
