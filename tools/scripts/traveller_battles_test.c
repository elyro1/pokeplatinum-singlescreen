#include "port/gameplay/traveller_cast.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "generated/species.h"

#include "port/gameplay/travellers.h"
#include "port/gameplay/wild_randomizer.h"

static const u16 sPseudo[] = {
    SPECIES_DRATINI, SPECIES_DRAGONAIR, SPECIES_DRAGONITE, SPECIES_LARVITAR, SPECIES_PUPITAR, SPECIES_TYRANITAR, SPECIES_BAGON, SPECIES_SHELGON,
    SPECIES_SALAMENCE, SPECIES_BELDUM, SPECIES_METANG, SPECIES_METAGROSS, SPECIES_GIBLE, SPECIES_GABITE, SPECIES_GARCHOMP
};

static BOOL IsPseudo(u16 species)
{
    for (int i = 0; i < NELEMS(sPseudo); i++) {
        if (sPseudo[i] == species) {
            return TRUE;
        }
    }
    return FALSE;
}

// Only the legendary Pokemon have no strength in the table.
static BOOL IsLegendary(u16 species)
{
    return WildRandomizer_Strength(species) == 0;
}

static void Teams(void)
{
    static const u8 sLeast[] = { 1, 2, 2, 3, 3, 3, 3, 4, 4, 5 }, sMost[] = { 2, 3, 3, 3, 3, 4, 4, 5, 5, 6 };
    static const u8 sLevels[] = { 10, 18, 24, 28, 34, 38, 42, 46, 54, 68 };
    int owners = 0;

    for (int person = 0; person < TravellerCast_Count(); person++) {
        BOOL hasLegendary = FALSE;
        for (int stage = 0; stage < NELEMS(sLeast); stage++) {
            for (int gap = 0; gap <= 30; gap += 3) {
                for (int with = 0; with < 2; with++) {
                    int highest = sLevels[stage], average = highest > gap ? highest - gap : 1, partner = -1;
                    TravellerProgress progress = { .badges = stage < 9 ? stage : 8, .champion = stage == 9, .highest = highest, .average = average };
                    TravellerMon mons[MAX_PARTY_SIZE], again[MAX_PARTY_SIZE];
                    int size = TravellerCast_Team(person, &progress, with, mons, &partner);

                    assert(size >= sLeast[stage] && size <= sMost[stage]);
                    assert(TravellerCast_Team(person, &progress, with, again, NULL) == size);
                    assert(mons[size - 1].level == highest);
                    assert(partner >= 0 && partner < size && mons[partner].member == 0);
                    for (int i = 0; i < size; i++) {
                        assert(again[i].species == mons[i].species && again[i].level == mons[i].level);
                        assert(mons[i].species != SPECIES_NONE && mons[i].level >= 2 && mons[i].level <= highest);
                        assert(mons[i].level + 1 >= average);
                        assert(!IsPseudo(mons[i].species) || (stage >= 5 && TravellerCast_IsVeteran(person)));
                        assert(!IsLegendary(mons[i].species) || (stage == 9 && with && i == size - 1));
                        hasLegendary |= IsLegendary(mons[i].species);
                        for (int j = 0; j < i; j++) {
                            assert(mons[i].species != mons[j].species && mons[i].member != mons[j].member);
                        }
                    }
                    if (stage >= 7 && TravellerCast_IsVeteran(person) && !(stage == 9 && with)) {
                        assert(IsPseudo(mons[size - 1].species));
                    }
                }
            }
        }
        owners += hasLegendary;
        assert(!hasLegendary || TravellerCast_IsVeteran(person));
    }
    printf("%d people, %d with a legendary Pokémon\n", TravellerCast_Count(), owners);
    assert(owners == 11);
}

// Without a party, and with levels past the end
static void Extremes(void)
{
    static const TravellerProgress sProgress[] = { { 0 }, { .badges = 8, .champion = TRUE, .highest = 100, .average = 100 }, { .badges = 20, .highest = 255, .average = 255 } };
    for (int person = 0; person < TravellerCast_Count(); person++) {
        for (int i = 0; i < NELEMS(sProgress); i++) {
            TravellerMon mons[MAX_PARTY_SIZE];
            int size = TravellerCast_Team(person, &sProgress[i], TRUE, mons, NULL);
            assert(size >= 1 && size <= MAX_PARTY_SIZE);
            for (int j = 0; j < size; j++) {
                assert(mons[j].level >= 1 && mons[j].level <= MAX_POKEMON_LEVEL);
            }
        }
    }
}

// Everybody gets out, and the one who walks along is theirs.
static void OnTheRoad(void)
{
    int trips[96] = { 0 }, quiet = 0;
    assert(TravellerCast_Count() <= NELEMS(trips));
    for (int road = 0; road < Travellers_RoadCount(); road++) {
        for (s64 slot = 5000000; slot < 5000000 + 576 * 30; slot++) {
            TravelTrip trip;
            if (!Travellers_GetTrip(road, slot % 2, slot, &trip)) {
                continue;
            }
            if (trip.person == TRAVELLER_NOBODY) {
                quiet++;
                continue;
            }
            trips[trip.person]++;
            assert(trip.partner == SPECIES_NONE || trip.partner == TravellerCast_Partner(trip.person));
        }
    }
    int least = trips[0], most = trips[0];
    for (int person = 0; person < TravellerCast_Count(); person++) {
        least = trips[person] < least ? trips[person] : least;
        most = trips[person] > most ? trips[person] : most;
    }
    printf("in 30 days each sets out %d to %d times, and those who never battle %d times\n", least, most, quiet);
    assert(least > 0);
}

int main(void)
{
    Teams();
    Extremes();
    OnTheRoad();
    puts("traveller battles test: ok");
    return 0;
}
