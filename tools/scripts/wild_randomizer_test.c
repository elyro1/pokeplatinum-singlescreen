// Checks randomizedWildEncounters' mapping for test_wild_randomizer.py.
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../../src/port/gameplay/wild_randomizer.c"

static GameplayConfig sConfig;

GameplayConfig *GameplayConfig_Get(void)
{
    return &sConfig;
}

SaveData *SaveData_Ptr(void)
{
    return NULL;
}

TrainerInfo *SaveData_GetTrainerInfo(SaveData *saveData)
{
    return NULL;
}

u32 TrainerInfo_ID(const TrainerInfo *info)
{
    return 0;
}

u16 StarterRandomizer_MapSpecies(SaveData *saveData, u16 species)
{
    return species;
}

BOOL Pokedex_IsNationalDexObtained(const Pokedex *pokedex)
{
    return FALSE;
}

static void CheckFits(void)
{
    assert(WildRandomizer_FitToLevel(0, SPECIES_ZUBAT, 40) == SPECIES_CROBAT);
    assert(WildRandomizer_FitToLevel(0, SPECIES_ZUBAT, 30) == SPECIES_GOLBAT);
    assert(WildRandomizer_FitToLevel(0, SPECIES_CROBAT, 15) == SPECIES_ZUBAT);
    assert(WildRandomizer_FitToLevel(0, SPECIES_CROBAT, 28) == SPECIES_GOLBAT);
    assert(WildRandomizer_FitToLevel(0, SPECIES_GENGAR, 22) == SPECIES_GASTLY);
    assert(WildRandomizer_FitToLevel(0, SPECIES_PIKACHU, 3) == SPECIES_PICHU);
    assert(WildRandomizer_FitToLevel(0, SPECIES_PIKACHU, 20) == SPECIES_PIKACHU);
    assert(WildRandomizer_FitToLevel(0, SPECIES_EEVEE, 20) == SPECIES_EEVEE);
    assert(WildRandomizer_FitToLevel(0, SPECIES_GYARADOS, 10) == SPECIES_MAGIKARP);
    assert(WildRandomizer_FitToLevel(0, SPECIES_MAGIKARP, 25) == SPECIES_GYARADOS);
    assert(WildRandomizer_FitToLevel(0, SPECIES_NINCADA, 30) == SPECIES_NINJASK);
    assert(WildRandomizer_FitToLevel(0, SPECIES_SNORUNT, 50) == SPECIES_GLALIE);
    assert(WildRandomizer_FitToLevel(0, SPECIES_GENGAR, 30) == SPECIES_HAUNTER);
    assert(WildRandomizer_FitToLevel(0, SPECIES_GASTLY, 45) == SPECIES_GENGAR);
    assert(WildRandomizer_FitToLevel(0, SPECIES_CHANSEY, 1) == SPECIES_HAPPINY);
    assert(WildRandomizer_FitToLevel(0, SPECIES_GARCHOMP, 5) == SPECIES_GIBLE);
    assert(WildRandomizer_FitToLevel(0, SPECIES_GARCHOMP, WILD_RANDOMIZER_NO_LEVEL) == SPECIES_GARCHOMP);
    // Eevee's branch differs between saves but stays an Eeveelution without a location or gender method.
    for (u32 id = 0; id < 64; id++) {
        u16 evolved = WildRandomizer_FitToLevel(id, SPECIES_EEVEE, 50);
        assert(evolved == SPECIES_VAPOREON || evolved == SPECIES_JOLTEON || evolved == SPECIES_FLAREON
            || evolved == SPECIES_ESPEON || evolved == SPECIES_UMBREON);
    }
}

static void CheckMapping(u32 trainerID, const u16 *starters, long *within, long *total, int *worst)
{
    BOOL seen[NATIONAL_DEX_COUNT + 1] = { FALSE };

    for (u16 species = 1; species <= NATIONAL_DEX_COUNT; species++) {
        u16 mapped = WildRandomizer_MapSpeciesForID(trainerID, starters, species, WILD_RANDOMIZER_NO_LEVEL);
        assert(mapped >= 1 && mapped <= NATIONAL_DEX_COUNT);
        assert(!seen[mapped]);
        seen[mapped] = TRUE;
        assert(WildRandomizer_SourceSpeciesForID(trainerID, starters, mapped) == species);

        if (!IsShuffled(species, starters)) {
            assert(mapped == species);
            continue;
        }
        assert(IsShuffled(mapped, starters));
        int diff = (int)sSpecies[species].bst - (int)sSpecies[mapped].bst;
        diff = diff < 0 ? -diff : diff;
        int percent = diff * 100 / sSpecies[species].bst;
        *within += percent <= 15;
        *total += 1;
        *worst = percent > *worst ? percent : *worst;

        // Fitted forms stay in the shuffled pool: no legendary, Unown or starter appears by evolving.
        for (u8 level = 1; level <= 100; level += 9) {
            assert(IsShuffled(WildRandomizer_MapSpeciesForID(trainerID, starters, species, level), starters));
        }
    }
    assert((WildRandomizer_EarlyHMCoverage(trainerID, starters) & WILD_RANDOMIZER_REQUIRED_HMS) == WILD_RANDOMIZER_REQUIRED_HMS);
}

int main(void)
{
    CheckFits();

    u16 starters[WILD_RANDOMIZER_STARTER_SPECIES];
    memcpy(starters, sSinnohStarters, sizeof(starters));
    long within = 0, total = 0;
    int worst = 0, ids = 0;

    for (u32 i = 0; i < 400; i++) {
        u32 trainerID = i < 200 ? i : Mix(i);
        CheckMapping(trainerID, starters, &within, &total, &worst);
        ids++;
    }

    // Randomized starters: other lines leave the pool, the Sinnoh ones join it.
    static const u16 sOtherStarters[WILD_RANDOMIZER_STARTER_SPECIES] = {
        SPECIES_BULBASAUR, SPECIES_IVYSAUR, SPECIES_VENUSAUR, SPECIES_CYNDAQUIL, SPECIES_QUILAVA, SPECIES_TYPHLOSION, SPECIES_MUDKIP, SPECIES_MARSHTOMP, SPECIES_SWAMPERT
    };
    for (u32 trainerID = 0; trainerID < 50; trainerID++) {
        CheckMapping(trainerID, sOtherStarters, &within, &total, &worst);
        assert(WildRandomizer_MapSpeciesForID(trainerID, sOtherStarters, SPECIES_BULBASAUR, 5) == SPECIES_BULBASAUR);
        ids++;
    }

    // Deterministic: a rebuild after another save gives the same mapping.
    u16 first = WildRandomizer_MapSpeciesForID(12345, starters, SPECIES_STARLY, 3);
    WildRandomizer_MapSpeciesForID(54321, starters, SPECIES_STARLY, 3);
    assert(WildRandomizer_MapSpeciesForID(12345, starters, SPECIES_STARLY, 3) == first);

    // Excluded species never move.
    assert(WildRandomizer_MapSpeciesForID(7, starters, SPECIES_UNOWN, 20) == SPECIES_UNOWN);
    assert(WildRandomizer_MapSpeciesForID(7, starters, SPECIES_GIRATINA, 47) == SPECIES_GIRATINA);
    assert(WildRandomizer_MapSpeciesForID(7, starters, SPECIES_TURTWIG, 5) == SPECIES_TURTWIG);

    // Off: the runtime entry points leave everything alone.
    sConfig.randomizedWildEncounters = FALSE;
    assert(WildRandomizer_MapSpecies(SPECIES_STARLY, 3) == SPECIES_STARLY);
    assert(!WildRandomizer_LocalDexCountsAsComplete(TRUE));
    sConfig.randomizedWildEncounters = TRUE;
    assert(WildRandomizer_LocalDexCountsAsComplete(TRUE) && !WildRandomizer_LocalDexCountsAsComplete(FALSE));

    printf("%d %ld %ld %d\n", ids, within, total, worst);
    return 0;
}
