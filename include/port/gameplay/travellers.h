#ifndef POKEPLATINUM_PORT_TRAVELLERS_H
#define POKEPLATINUM_PORT_TRAVELLERS_H

#include <nitro/types.h>

#include "field/field_system_decl.h"

#include "map_object.h"
#include "string_template.h"

// The Travellers setting: people who walk from town to town (docs/living_world.md). Who sets out, when,
// and how far they have come follows from the date and time alone. Only those near the player
// exist; nothing is saved.

#define TRAVEL_SLOT_SECONDS 150 // At most one sets out in each, per road and direction.
#define TRAVEL_SLOTS_BACK   4 // No trip takes longer than this many.

typedef struct TravelTrip {
    int road;
    BOOL back; // From the road's second end to its first
    s64 departure; // Seconds
    u32 roll;
    int kind;
    int person; // traveller_cast.h, or TRAVELLER_NOBODY
    u16 partner; // The first stage of the species that walks along, or SPECIES_NONE
} TravelTrip;

typedef struct TravelPlace {
    int leg; // Counted from the trip's start
    int step; // Tiles from the door it began at
    int x, z;
    int dir; // The way they look
    int restSeconds; // Left of a stop, or 0
} TravelPlace;

enum TravelState {
    TRAVEL_INDOORS, // Between two legs, out of sight
    TRAVEL_OUTSIDE,
    TRAVEL_ARRIVED,
};

// Rules. A slot is the number of TRAVEL_SLOT_SECONDS since day 0 (RTC_ConvertDateToDay).
int Travellers_RoadCount(void);
BOOL Travellers_GetTrip(int road, BOOL back, s64 slot, TravelTrip *trip);
enum TravelState Travellers_Locate(const TravelTrip *trip, int milliseconds, TravelPlace *place);
int Travellers_LegCount(int road);
int Travellers_LegSteps(int road, BOOL back, int leg);
void Travellers_GetTile(int road, BOOL back, int leg, int step, int *x, int *z);
u16 Travellers_Destination(const TravelTrip *trip); // MAP_HEADER_*

// The field was entered behind a black screen: everybody is where the clock has them.
void Travellers_Arrive(void);
void Travellers_Update(FieldSystem *field);
// Only walkers on the road or at a rest stop, away from doors.
BOOL Travellers_GetSocialInfo(FieldSystem *field, const MapObject *object, int *nature, BOOL *passing);
// A partner on the road, excluding door transitions.
MapObject *Travellers_GetPartner(FieldSystem *field, int index);
// Fills in the names a line needs and returns its message. If they want a battle, it is a question.
u16 Travellers_Talk(FieldSystem *field, const MapObject *object, StringTemplate *names, BOOL *wantsBattle);
// Gets the one spoken to ready to battle and returns the trainer ID (traveller_battles.h).
u16 Travellers_PrepareBattle(FieldSystem *field);

typedef struct TravellerSnapshot {
    int road, kind, person, partner;
    int wish; // enum TravellerWish
    int x, z;
    BOOL back, resting;
} TravellerSnapshot;

#define TRAVELLERS_MAX 4
BOOL Travellers_GetSnapshot(FieldSystem *field, int index, TravellerSnapshot *snapshot);

#endif
