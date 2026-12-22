// Hashes everything the randomizers pick for a seed, for test_world_seed.py.
#include <stdio.h>

#include "constants/species.h"

#include "port/gameplay/gym_leader_shuffle.h"
#include "port/gameplay/starter_randomizer.h"
#include "port/gameplay/wild_randomizer.h"

static const u16 sSinnohLines[WILD_RANDOMIZER_STARTER_SPECIES] = {
    SPECIES_TURTWIG, SPECIES_GROTLE, SPECIES_TORTERRA, SPECIES_CHIMCHAR, SPECIES_MONFERNO, SPECIES_INFERNAPE, SPECIES_PIPLUP, SPECIES_PRINPLUP, SPECIES_EMPOLEON
};

static void HashAdd(u64 *hash, u16 value)
{
    *hash = (*hash ^ (value & 0xFF)) * 0x100000001B3ull;
    *hash = (*hash ^ (value >> 8)) * 0x100000001B3ull;
}

static u64 WorldHash(u32 seed, BOOL randomizedStarters)
{
    static const u8 sLevels[] = { WILD_RANDOMIZER_NO_LEVEL, 3, 12, 20, 28, 36, 44, 60 };
    u64 hash = 0xCBF29CE484222325ull;
    u16 starters[WILD_RANDOMIZER_STARTER_SPECIES];
    for (int i = 0; i < WILD_RANDOMIZER_STARTER_SPECIES; i++) {
        starters[i] = randomizedStarters ? StarterRandomizer_MapSpeciesForSeed(seed, sSinnohLines[i]) : sSinnohLines[i];
        HashAdd(&hash, starters[i]);
    }
    u8 leaders[GYM_LEADER_COUNT];
    GymLeaderShuffle_LeadersForSeed(seed, leaders);
    for (int gym = 0; gym < GYM_LEADER_COUNT; gym++) {
        HashAdd(&hash, leaders[gym]);
    }
    for (u16 species = 1; species <= NATIONAL_DEX_COUNT; species++) {
        for (u32 i = 0; i < sizeof(sLevels); i++) {
            HashAdd(&hash, WildRandomizer_MapSpeciesForSeed(seed, starters, species, sLevels[i]));
        }
    }
    return hash;
}
