#include "port/gameplay/starter_randomizer.h"

#include "constants/species.h"

#include "port/gameplay/gameplay_config.h"

#include "save_player.h"
#include "trainer_info.h"

#define STARTER_TYPES       3
#define STARTER_GENERATIONS 4
#define STARTER_STAGES      3

// [type][generation - 1][stage]; types are in Sinnoh's slot order: grass, fire, water.
static const u16 sStarterLines[STARTER_TYPES][STARTER_GENERATIONS][STARTER_STAGES] = {
    {
        { SPECIES_BULBASAUR, SPECIES_IVYSAUR, SPECIES_VENUSAUR },
        { SPECIES_CHIKORITA, SPECIES_BAYLEEF, SPECIES_MEGANIUM },
        { SPECIES_TREECKO, SPECIES_GROVYLE, SPECIES_SCEPTILE },
        { SPECIES_TURTWIG, SPECIES_GROTLE, SPECIES_TORTERRA },
    },
    {
        { SPECIES_CHARMANDER, SPECIES_CHARMELEON, SPECIES_CHARIZARD },
        { SPECIES_CYNDAQUIL, SPECIES_QUILAVA, SPECIES_TYPHLOSION },
        { SPECIES_TORCHIC, SPECIES_COMBUSKEN, SPECIES_BLAZIKEN },
        { SPECIES_CHIMCHAR, SPECIES_MONFERNO, SPECIES_INFERNAPE },
    },
    {
        { SPECIES_SQUIRTLE, SPECIES_WARTORTLE, SPECIES_BLASTOISE },
        { SPECIES_TOTODILE, SPECIES_CROCONAW, SPECIES_FERALIGATR },
        { SPECIES_MUDKIP, SPECIES_MARSHTOMP, SPECIES_SWAMPERT },
        { SPECIES_PIPLUP, SPECIES_PRINPLUP, SPECIES_EMPOLEON },
    },
};

static u32 MixTrainerID(u32 value)
{
    // Spreads sequential IDs so neighbouring saves get unrelated starters.
    value ^= value >> 16;
    value *= 0x7FEB352D;
    value ^= value >> 15;
    value *= 0x846CA68B;
    value ^= value >> 16;
    return value;
}

u8 StarterRandomizer_GenerationFor(u32 trainerID, int type)
{
    if (type < 0 || type >= STARTER_TYPES) {
        return STARTER_GENERATIONS;
    }
    return (u8)(((MixTrainerID(trainerID) >> (type * 8)) & 0xFF) % STARTER_GENERATIONS + 1);
}

u16 StarterRandomizer_MapSpeciesForID(u32 trainerID, u16 species)
{
    for (int type = 0; type < STARTER_TYPES; type++) {
        for (int stage = 0; stage < STARTER_STAGES; stage++) {
            if (sStarterLines[type][STARTER_GENERATIONS - 1][stage] == species) {
                return sStarterLines[type][StarterRandomizer_GenerationFor(trainerID, type) - 1][stage];
            }
        }
    }
    return species;
}

u16 StarterRandomizer_MapSpecies(SaveData *saveData, u16 species)
{
    if (!GameplayConfig_Get()->randomizedStarters || saveData == NULL) {
        return species;
    }
    return StarterRandomizer_MapSpeciesForID(TrainerInfo_ID(SaveData_GetTrainerInfo(saveData)), species);
}
