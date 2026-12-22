#ifndef POKEPLATINUM_PORT_GAMEPLAY_LEGENDARIES_H
#define POKEPLATINUM_PORT_GAMEPLAY_LEGENDARIES_H

#include <nitro/types.h>

#include "constants/scrcmd.h"
#include "generated/distribution_events.h"

#include "field/field_system_decl.h"

#include "field_task.h"
#include "savedata.h"

// How the legendaries and mythicals Platinum doesn't offer by itself are obtained, each part after the League
// and with its own setting. Dialogue and battles are in scripts_legendaries.s.
//
// mythicalEvents: the Member Card, Oak's Letter and Azure Flute start their events by themselves, and
//     people in Sinnoh hand them out.
// frontierBrainMythicals: a gold print comes with Mew (Tower), Celebi (Hall), Jirachi (Arcade), Deoxys
//     (Factory) or Manaphy (Castle). The Exchange Service Corner hands over what wasn't received.
// extraRoamers: once the birds are caught or defeated, Oak sends out Raikou, Entei and Suicune, then
//     Latias and Latios. They live in the run file (run_config.h).
// hiddenLegendaries: Lugia, Ho-Oh, Groudon, Kyogre, Rayquaza and Mewtwo stand on the map. A defeated one is
//     back after the League.

// LEGENDARY_EVENT_*: whether the person asked about it has something for the player now
BOOL Legendaries_CheckEvent(FieldSystem *fieldSystem, u32 event);
// Whether an event works without the Mystery Gift that normally unlocks it
BOOL Legendaries_IsEventUnlocked(enum DistributionEvent eventID);

// The next mythical a Frontier Brain owes the player; SPECIES_NONE for none
u16 Legendaries_NextBrainGift(FieldSystem *fieldSystem, BOOL hereOnly);
u32 Legendaries_GiveBrainGift(FieldSystem *fieldSystem, u16 species); // BRAIN_GIFT_*

// Starts the next wave if it's due and brings back defeated roamers; ROAMERS_* says which
u32 Legendaries_SendOutRoamers(FieldSystem *fieldSystem);
// For SystemVars_SetRoamingSpeciesState; ignores species that aren't extra roamers
void Legendaries_SetRoamerState(u16 species, u16 state);

// The hidden legendary of the player's map; SPECIES_NONE for none
u16 Legendaries_HiddenSpecies(FieldSystem *fieldSystem);
void Legendaries_StartHiddenBattle(FieldTask *task, u16 localID, u8 level, int *resultMask);
u32 Legendaries_FinishHiddenBattle(FieldSystem *fieldSystem, int resultMask); // HIDDEN_LEGENDARY_*

// Called along with a map's own init scripts (enum InitScriptType): shows or hides its hidden legendary
void Legendaries_OnInitScript(FieldSystem *fieldSystem, u8 initScriptType);
// The player entered the Hall of Fame: defeated legendaries can be found again
void Legendaries_OnLeagueCleared(SaveData *saveData);

#endif
