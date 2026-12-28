#include "port/gameplay/traveller_cast.h"

#include "generated/object_events_gfx.h"
#include "generated/species.h"
#include "generated/trainer_classes.h"

#include "port/gameplay/wild_randomizer.h"

#include "res/text/bank/travellers.h"

typedef struct TravellerPerson {
    u16 graphicsID;
    u8 trainerClass;
    u16 name;
    BOOL veteran;
    u16 legendary;
    u16 species[MAX_PARTY_SIZE];
} TravellerPerson;

#include "traveller_cast_data.h"

#define PSEUDO_SLOT     3 // A veteran's pseudo-legendary family
#define PSEUDO_ACE_FROM 7 // Badges before it leads the team
#define CHAMPION_SIZE   5
#define MIN_LEVEL       2

// By badges. Some bring one more.
static const u8 sSizes[] = { 1, 2, 2, 3, 3, 3, 3, 4, 4 };
#define FIXED_SIZE_FROM 3 // With so many badges everybody brings the same number,
#define FIXED_SIZE_TO   4 // up to this many.

static u32 Mix(u32 hash, u32 value)
{
    hash ^= value + 0x9E3779B9 + (hash << 6) + (hash >> 2);
    hash = (hash ^ (hash >> 16)) * 0x85EBCA6B;
    hash = (hash ^ (hash >> 13)) * 0xC2B2AE35;
    return hash ^ (hash >> 16);
}

int TravellerCast_Count(void)
{
    return NELEMS(sPeople);
}

int TravellerCast_Pick(u16 graphicsID, u32 roll)
{
    int fitting[NELEMS(sPeople)], count = 0;
    for (int i = 0; i < NELEMS(sPeople); i++) {
        if (sPeople[i].graphicsID == graphicsID) {
            fitting[count++] = i;
        }
    }
    return count != 0 ? fitting[roll % count] : TRAVELLER_NOBODY;
}

u8 TravellerCast_Class(int person)
{
    return sPeople[person].trainerClass;
}

u16 TravellerCast_Name(int person)
{
    return sPeople[person].name;
}

BOOL TravellerCast_IsVeteran(int person)
{
    return sPeople[person].veteran;
}

u16 TravellerCast_Partner(int person)
{
    return sPeople[person].species[0];
}

static u16 Grow(int person, u16 species, int level)
{
    // Families that branch take the same way every time.
    return WildRandomizer_FitToLevel(Mix('G', person), species, level);
}

// Of all but the strongest: between the average and the highest
static int LevelOf(int person, int slot, const TravellerProgress *progress)
{
    int gap = progress->highest > progress->average ? progress->highest - progress->average : 0;
    int level = progress->average + gap * (int)(Mix(Mix('L', person), slot) % 4) / 4 - 1;
    return level < MIN_LEVEL ? MIN_LEVEL : level > MAX_POKEMON_LEVEL ? MAX_POKEMON_LEVEL : level;
}

static int TeamSize(int person, const TravellerProgress *progress)
{
    int badges = progress->badges < 0 ? 0 : progress->badges > NELEMS(sSizes) - 1 ? NELEMS(sSizes) - 1 : progress->badges;
    BOOL more = Mix('N', person) % 2;
    if (progress->champion) {
        return CHAMPION_SIZE + (more || sPeople[person].veteran);
    }
    if (badges >= FIXED_SIZE_FROM && badges <= FIXED_SIZE_TO) {
        return sSizes[badges];
    }
    return sSizes[badges] + (more || (badges > FIXED_SIZE_TO && sPeople[person].veteran));
}

int TravellerCast_Team(int person, const TravellerProgress *progress, BOOL withLegendary, TravellerMon mons[MAX_PARTY_SIZE], int *partnerSlot)
{
    const TravellerPerson *who = &sPeople[person];
    int size = TeamSize(person, progress), ace = 0, best = -1;
    int highest = progress->highest < MIN_LEVEL ? MIN_LEVEL : progress->highest > MAX_POKEMON_LEVEL ? MAX_POKEMON_LEVEL : progress->highest;
    BOOL legendary = withLegendary && progress->champion && who->legendary != SPECIES_NONE;

    for (int i = 0; i < size; i++) {
        int strength = WildRandomizer_Strength(Grow(person, who->species[i], highest));
        if (who->veteran && i == PSEUDO_SLOT && progress->badges >= PSEUDO_ACE_FROM) {
            strength = 1000;
        }
        if (strength > best) {
            best = strength;
            ace = i;
        }
    }
    for (int i = 0, slot = 0; i < size; i++) {
        BOOL leads = i == ace && !legendary;
        // The legendary Pokemon takes the place of the last one, never of the one that walks along.
        if (legendary && i == size - 1) {
            break;
        }
        int level = leads ? highest : LevelOf(person, i, progress);
        level = level < highest ? level : highest;
        int place = leads ? size - 1 : slot++;
        mons[place] = (TravellerMon) { .species = Grow(person, who->species[i], level), .level = level, .member = i };
        if (i == 0 && partnerSlot != NULL) {
            *partnerSlot = place;
        }
    }
    if (legendary) {
        mons[size - 1] = (TravellerMon) { .species = who->legendary, .level = highest, .member = MAX_PARTY_SIZE };
    }
    return size;
}
