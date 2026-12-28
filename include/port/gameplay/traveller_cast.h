#ifndef POKEPLATINUM_PORT_TRAVELLER_CAST_H
#define POKEPLATINUM_PORT_TRAVELLER_CAST_H

#include <nitro/types.h>

#include "constants/pokemon.h"

// The travellers who battle (docs/living_world.md): the same people every time, each with a team of their own that
// grows with the player's progress. Only rules here, nothing is saved.

#define TRAVELLER_NOBODY (-1)

// What the teams go by
typedef struct TravellerProgress {
    int badges;
    BOOL champion; // The Hall of Fame has been entered
    int highest, average; // Levels of the player's party, within any level cap
} TravellerProgress;

typedef struct TravellerMon {
    u16 species;
    u8 level;
    u8 member; // Which of the person's, however much it has grown
} TravellerMon;

int TravellerCast_Count(void);
// One of those with this sprite, or TRAVELLER_NOBODY when they don't battle.
int TravellerCast_Pick(u16 graphicsID, u32 roll);
u8 TravellerCast_Class(int person);
u16 TravellerCast_Name(int person); // Message of the travellers' text bank
// Ace Trainers, experts and collectors
BOOL TravellerCast_IsVeteran(int person);
// The first stage of the Pokemon that walks along
u16 TravellerCast_Partner(int person);
// Returns the size. The last Pokemon is the strongest, and has the highest level. withLegendary: those who have a
// legendary Pokemon bring it, once the player is Champion. partnerSlot (may be NULL) gets the place of the one that walks
// along, which is always there.
int TravellerCast_Team(int person, const TravellerProgress *progress, BOOL withLegendary, TravellerMon mons[MAX_PARTY_SIZE], int *partnerSlot);

#endif // POKEPLATINUM_PORT_TRAVELLER_CAST_H
