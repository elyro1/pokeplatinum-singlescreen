#include <assert.h>
#include <stdio.h>
#include <string.h>

// Include the item implementation to exercise its internal EV update calculation.
#include "../../src/item_use_pokemon.c"
#include "port/gameplay/feebas_spots.h"
#include "port/gameplay/level_cap.h"

static BOOL SameValues(const GameplayConfig *a, const GameplayConfig *b)
{
    for (unsigned int i = 0; i < GameplayConfig_OptionCount(); i++) {
        if (GameplayConfig_GetOptionValue(a, i) != GameplayConfig_GetOptionValue(b, i)) {
            return FALSE;
        }
    }
    return TRUE;
}

// The built-in defaults are the Single-screen mod preset.
static void AssertDefaults(void)
{
    const GameplayConfig *config = GameplayConfig_Get();
    GameplayConfig preset;
    GameplayConfig_LoadPreset(&preset, GAMEPLAY_PRESET_SINGLE_SCREEN_MOD);
    assert(SameValues(config, &preset));
    assert(config->forgettableHMs && config->infiniteTMs && config->levelUpHeldItemEvolutions);
    assert(config->feebasWaterStoneEvolution && config->instantHoneyTrees && config->guaranteedFishing);
    assert(config->instantSpiritomb && config->regisWithoutEventRegigigas && config->gbaSlotAllGames && config->raisedRareEncounterRates && config->missingWildSpecies && config->unlimitedVitaminEVs);
    assert(config->bpShopStarters && config->mythicalEvents && config->frontierBrainMythicals && config->extraRoamers && config->hiddenLegendaries);
    assert(config->freeMoveRelearning && config->freeMoveTutors && config->mainStoryMoveTutors);
    assert(config->natureAndIVNPCs && config->unlearnedHMs && config->nuzlockeHMFallback && config->unlimitedGreatMarshSteps && config->disableOverworldPoisonDamage);
    assert(config->betterMunchlaxOdds && config->weekdayEventsAnyDay && config->multipleRegisteredItems);
    assert(!config->partyMenuPC && !config->typeEffectivenessHints && !config->partyExpShare && !config->prohibitBattleItems);
    assert(config->tradeEvolutionLevel == 36 && config->eggHatchSpeedMultiplier == 5);
    assert(config->shinyRolls == 16 && config->rareCandyBPPrice == 1 && config->bpPricePercent == 25);
    assert(config->friendshipGainMultiplier == 2 && config->catchRateMultiplier == 1);
    assert(config->expCap == EXP_CAP_NONE && config->levelCapExpBoost && config->rareCandyRespectsCap);
    assert(config->expMultiplier == EXP_MULTIPLIER_1);
    assert(config->berryGrowthSpeed == BERRY_GROWTH_SPEED_4 && config->berryYieldMultiplier == BERRY_YIELD_MULTIPLIER_3);
    assert(config->feebasSpots == FEEBAS_SPOTS_64 && config->battleBerries == BATTLE_BERRIES_REFILL);
}

// Parses text over the active rules, as loading a run file does.
static void Parse(const char *text)
{
    assert(GameplayConfig_ParseText(text, GameplayConfig_Get()));
}

static void TestParse(void)
{
    GameplayConfig_Init();
    AssertDefaults();

    // Every setting can be overridden, including numeric boundaries and all boolean forms.
    Parse("[Gameplay]\n"
                "prohibitBattleItems=true\n"
                "forceSetBattleStyle=TRUE\n"
                "unlimitedVitaminEVs=1\n"
                "bpPricePercent=200\n"
                "rareCandyBPPrice=0\n"
                "forgettableHMs=1\n"
                "unlearnedHMs=true\n"
                "freeMoveRelearning=false\n"
                "freeMoveTutors=FALSE\n"
                "mainStoryMoveTutors=0\n"
                "unlimitedGreatMarshSteps=true\n"
                "zeroEggCycles=TRUE\n"
                "instantHoneyTrees=1\n"
                "guaranteedFishing=true\n"
                "infiniteTMs=true\n"
                "levelUpHeldItemEvolutions=TRUE\n"
                "natureAndIVNPCs=true\n"
                "instantSpiritomb=1\n"
                "regisWithoutEventRegigigas=false\n"
                "gbaSlotAllGames=false\n"
                "raisedRareEncounterRates=false\n"
                "missingWildSpecies=false\n"
                "feebasWaterStoneEvolution=true\n"
                "disableOverworldPoisonDamage=TRUE\n"
                "bpShopStarters=false\n"
                "mythicalEvents=false\n"
                "frontierBrainMythicals=false\n"
                "extraRoamers=false\n"
                "hiddenLegendaries=false\n"
                "randomizedStarters=true\n"
                "expCap=soft\n"
                "levelCapExpBoost=true\n"
                "rareCandyRespectsCap=false\n"
                "tradeEvolutionLevel=100\n"
                "shinyRolls=100\n"
                "friendshipGainMultiplier=10\n"
                "eggHatchSpeedMultiplier=0\n"
                "catchRateMultiplier=10\n");
    GameplayConfig *config = GameplayConfig_Get();
    assert(config->prohibitBattleItems == TRUE);
    assert(config->forceSetBattleStyle == TRUE);
    assert(config->unlimitedVitaminEVs == TRUE);
    assert(config->bpPricePercent == 200);
    assert(config->rareCandyBPPrice == 0);
    assert(config->forgettableHMs == TRUE);
    assert(config->unlearnedHMs == TRUE);
    assert(config->freeMoveRelearning == FALSE);
    assert(config->freeMoveTutors == FALSE);
    assert(config->mainStoryMoveTutors == FALSE);
    assert(config->unlimitedGreatMarshSteps == TRUE);
    assert(config->zeroEggCycles == TRUE);
    assert(config->instantHoneyTrees == TRUE);
    assert(config->guaranteedFishing == TRUE);
    assert(config->infiniteTMs == TRUE);
    assert(config->levelUpHeldItemEvolutions == TRUE);
    assert(config->natureAndIVNPCs == TRUE);
    assert(config->instantSpiritomb == TRUE);
    assert(config->regisWithoutEventRegigigas == FALSE);
    assert(config->gbaSlotAllGames == FALSE);
    assert(config->raisedRareEncounterRates == FALSE);
    assert(config->missingWildSpecies == FALSE);
    assert(config->feebasWaterStoneEvolution == TRUE);
    assert(config->disableOverworldPoisonDamage == TRUE);
    assert(!config->bpShopStarters && !config->mythicalEvents && !config->frontierBrainMythicals && !config->extraRoamers && !config->hiddenLegendaries);
    assert(config->randomizedStarters == TRUE);
    assert(config->expCap == EXP_CAP_SOFT);
    assert(config->levelCapExpBoost == TRUE);
    assert(config->rareCandyRespectsCap == FALSE);
    assert(config->tradeEvolutionLevel == 100);
    assert(config->shinyRolls == 100);
    assert(config->friendshipGainMultiplier == 10);
    assert(config->eggHatchSpeedMultiplier == 0);
    assert(config->catchRateMultiplier == 10);

    // Removed options are ignored without affecting other defaults.
    Parse("[Gameplay]\nfastTrainerBattleIntro=all\nfastTrainerBattleIntro=invalid\nbpShopLegendaries=true\n");
    AssertDefaults();

    // Partial text inherits defaults. Unknown names/sections and invalid values are ignored.
    Parse("[Gameplay]\nprohibitBattleItems=1\nforceSetBattleStyle=TRUE\n"
          "freeMoveTutors=true\nfreeMoveRelearning=not-a-bool\n"
          "bpPricePercent=201\nrareCandyBPPrice=101\ntradeEvolutionLevel=101\n"
          "shinyRolls=999999999999999999999999999999999999\n"
          "friendshipGainMultiplier=11\neggHatchSpeedMultiplier=2.5\n"
          "catchRateMultiplier=2oops\nunknownOption=false\n"
          "expCap=hard\nexpCap=2\nexpCap=Soft\n"
          "expMultiplier=2.5\n"
          "berryGrowthSpeed=3\nberryYieldMultiplier=4\nfeebasSpots=All\nbattleBerries=forever\n"
          "[Other]\nprohibitBattleItems=false\n");
    assert(config->prohibitBattleItems == TRUE);
    assert(config->forceSetBattleStyle == TRUE);
    assert(config->freeMoveTutors == TRUE);
    assert(config->freeMoveRelearning == TRUE);
    assert(config->bpPricePercent == 25);
    assert(config->rareCandyBPPrice == 1);
    assert(config->tradeEvolutionLevel == 36);
    assert(config->shinyRolls == 16);
    assert(config->friendshipGainMultiplier == 2);
    assert(config->eggHatchSpeedMultiplier == 5);
    assert(config->catchRateMultiplier == 1);
    assert(config->expCap == EXP_CAP_HARD); // only names are accepted
    assert(config->expMultiplier == EXP_MULTIPLIER_1); // not one of the listed values
    assert(config->berryGrowthSpeed == BERRY_GROWTH_SPEED_4 && config->berryYieldMultiplier == BERRY_YIELD_MULTIPLIER_3);
    assert(config->feebasSpots == FEEBAS_SPOTS_64 && config->battleBerries == BATTLE_BERRIES_REFILL);

    Parse("[Gameplay]\nprohibitBattleItems=true\n");
    assert(config->prohibitBattleItems == TRUE);
    assert(config->forceSetBattleStyle == FALSE);
    assert(config->catchRateMultiplier == 1);

    // A syntax error rejects the whole text and leaves the rules alone.
    assert(!GameplayConfig_ParseText("[Gameplay]\nshinyRolls=3\ninvalid line\n", config));
    assert(config->prohibitBattleItems == TRUE && config->shinyRolls == 16);
}

// What GameplayConfig_WriteText writes reads back unchanged.
static void TestWriteText(void)
{
    GameplayConfig written, read;
    GameplayConfig_LoadPreset(&written, GAMEPLAY_PRESET_CLASSIC);
    written.expCap = EXP_CAP_SOFT;
    written.expMultiplier = EXP_MULTIPLIER_0_25;
    written.berryGrowthSpeed = BERRY_GROWTH_SPEED_24;
    written.berryYieldMultiplier = BERRY_YIELD_MULTIPLIER_10;
    written.feebasSpots = FEEBAS_SPOTS_ALL;
    written.battleBerries = BATTLE_BERRIES_INFINITE;
    written.randomizedTrainers = TRUE;
    written.shinyRolls = 99;
    SIM_ConfigText text = { 0 };
    GameplayConfig_WriteText(&text, &written);
    assert(GameplayConfig_ParseText(SIM_ConfigText_Get(&text), &read));
    assert(SameValues(&written, &read));
    SIM_ConfigText_Free(&text);
}

static void TestScaleExp(void)
{
    GameplayConfig_Init();
    GameplayConfig *config = GameplayConfig_Get();
    assert(GameplayConfig_ScaleExp(40) == 40);
    Parse("[Gameplay]\nexpMultiplier=1.5\n");
    assert(config->expMultiplier == EXP_MULTIPLIER_1_5 && GameplayConfig_ScaleExp(41) == 61);
    Parse("[Gameplay]\nexpMultiplier=10\n");
    assert(GameplayConfig_ScaleExp(40) == 400);
    Parse("[Gameplay]\nexpMultiplier=0.1\n");
    assert(GameplayConfig_ScaleExp(40) == 4);
    assert(GameplayConfig_ScaleExp(5) == 1); // never rounds a gain away
    assert(GameplayConfig_ScaleExp(0) == 0);
    GameplayConfig_Init();
}

static void TestBerries(void)
{
    GameplayConfig_Init();
    assert(GameplayConfig_ScaleBerryGrowthMinutes(180) == 45); // default 4x
    Parse("[Gameplay]\nberryGrowthSpeed=1\nberryYieldMultiplier=1\n");
    assert(GameplayConfig_ScaleBerryGrowthMinutes(180) == 180 && GameplayConfig_ScaleBerryYield(5) == 5);
    Parse("[Gameplay]\nberryGrowthSpeed=24\nberryYieldMultiplier=10\n");
    assert(GameplayConfig_ScaleBerryGrowthMinutes(180) == 7);
    assert(GameplayConfig_ScaleBerryGrowthMinutes(20) == 1); // at least a minute
    assert(GameplayConfig_ScaleBerryYield(20) == 200);
    assert(GameplayConfig_ScaleBerryYield(150) == 999); // bag limit
    assert(GameplayConfig_ScaleBerryYield(0) == 0);
    GameplayConfig_Init();
}

// The Mt. Coronet lake: 528 tiles.
static void TestFeebasSpots(void)
{
    const int numTiles = 528;
    const u32 rands[] = { 0, 0xFFFFFFFF, 0x12345678, 0xDEADBEEF, 0x80FF0107 };

    for (unsigned int r = 0; r < sizeof(rands) / sizeof(rands[0]); r++) {
        u32 rand = rands[r];
        int counts[FEEBAS_SPOTS_COUNT] = { 0 };
        for (int tile = 0; tile < numTiles; tile++) {
            // The original spots: one per quarter of the list.
            int quarter = tile / (numTiles / 4);
            BOOL original = tile % (numTiles / 4) == (int)((rand >> (24 - 8 * quarter)) & 0xFF) % (numTiles / 4);
            assert(FeebasSpots_IsSpot(rand, numTiles, tile, FEEBAS_SPOTS_4) == original);

            for (int spots = 0; spots < FEEBAS_SPOTS_COUNT; spots++) {
                BOOL isSpot = FeebasSpots_IsSpot(rand, numTiles, tile, spots);
                assert(!original || isSpot); // larger sets keep the original spots
                assert(isSpot == FeebasSpots_IsSpot(rand, numTiles, tile, spots)); // same all day
                counts[spots] += isSpot;
            }
        }
        assert(counts[FEEBAS_SPOTS_4] == 4 && counts[FEEBAS_SPOTS_16] == 16);
        assert(counts[FEEBAS_SPOTS_64] == 64 && counts[FEEBAS_SPOTS_ALL] == numTiles);
    }

    assert(!FeebasSpots_IsSpot(0, numTiles, numTiles, FEEBAS_SPOTS_ALL));
    assert(FeebasSpots_IsSpot(0, 20, 0, FEEBAS_SPOTS_64)); // a small list is all spots
}

// A save's rules apply while they are set, including later changes to them.
static void TestActive(void)
{
    GameplayConfig_Init();
    GameplayConfig save;
    GameplayConfig_LoadPreset(&save, GAMEPLAY_PRESET_CLASSIC);
    GameplayConfig_SetActive(&save);
    assert(GameplayConfig_Get() == &save && !GameplayConfig_Get()->infiniteTMs);
    save.infiniteTMs = TRUE;
    assert(GameplayConfig_Get()->infiniteTMs);
    GameplayConfig_SetActive(NULL);
    AssertDefaults();
}

static void TestOptions(void)
{
    assert(GameplayConfig_OptionCount() == 53);
    GameplayConfig values;
    GameplayConfig_LoadDefaults(&values);
    unsigned int fixed = 0;
    for (unsigned int i = 0; i < GameplayConfig_OptionCount(); i++) {
        GameplayConfigOption option;
        assert(GameplayConfig_GetOption(i, &option));
        assert(*option.name && *option.label && *option.group && (!option.description || *option.description));
        assert(strcmp(option.name, "fastTrainerBattleIntro") != 0);
        assert(strcmp(option.name, "disableLowHPBeep") != 0);
        assert(strcmp(option.name, "poketchRouteEncounters") != 0);
        // Only the randomizers are fixed at New Game.
        BOOL randomizer = strcmp(option.name, "randomizedStarters") == 0 || strcmp(option.name, "shuffledGymLeaders") == 0
            || strcmp(option.name, "randomizedTrainers") == 0 || strcmp(option.name, "randomizedWildEncounters") == 0;
        assert(option.fixedAtNewGame == randomizer);
        fixed += option.fixedAtNewGame;
        assert(GameplayConfig_SetOptionValue(&values, i, option.maximum));
        assert(GameplayConfig_GetOptionValue(&values, i) == option.maximum);
        assert(!GameplayConfig_SetOptionValue(&values, i, option.maximum + 1));
        assert(GameplayConfig_GetOptionValue(&values, i) == option.maximum);
        assert(GameplayConfig_SetOptionValue(&values, i, 0));
        assert(GameplayConfig_GetOptionValue(&values, i) == 0);
    }
    assert(fixed == 4);
    GameplayConfigOption option;
    assert(!GameplayConfig_GetOption(GameplayConfig_OptionCount(), &option));
    assert(!GameplayConfig_SetOptionValue(&values, GameplayConfig_OptionCount(), 0));

    GameplayConfig preset;
    GameplayConfig_LoadPreset(&preset, GAMEPLAY_PRESET_CLASSIC);
    assert(!preset.betterMunchlaxOdds && !preset.weekdayEventsAnyDay && !preset.multipleRegisteredItems);
    assert(!preset.partyMenuPC && !preset.typeEffectivenessHints && !preset.partyExpShare);
    assert(!preset.infiniteTMs && preset.bpPricePercent == 100 && preset.rareCandyBPPrice == 48);
    assert(preset.shinyRolls == 1 && preset.eggHatchSpeedMultiplier == 1 && preset.tradeEvolutionLevel == 0);
}

int main(void)
{
    TestParse();
    TestWriteText();
    TestScaleExp();
    TestBerries();
    TestFeebasSpots();
    TestActive();
    TestOptions();

    GameplayConfig_Init();
    GameplayConfig *config = GameplayConfig_Get();
    AssertDefaults();
    GameplayConfig_LoadPreset(config, GAMEPLAY_PRESET_CLASSIC);
    assert(CalculateEVUpdate(95, 0, 10) == 100);
    assert(CalculateEVUpdate(100, 0, 10) == EV_UNCHANGED);
    assert(GameplayConfig_GetBPPrice(ITEM_RARE_CANDY, 48) == 48);
    assert(GameplayConfig_GetBPPrice(ITEM_CHOICE_BAND, 48) == 48);

    config->unlimitedVitaminEVs = TRUE;

    assert(CalculateEVUpdate(100, 0, 10) == 110);
    assert(CalculateEVUpdate(249, 0, 10) == 255);
    assert(CalculateEVUpdate(255, 0, 10) == EV_UNCHANGED);
    assert(CalculateEVUpdate(100, 405, 10) == 105);
    assert(CalculateEVUpdate(100, 410, 10) == EV_UNCHANGED);
    assert(CalculateEVUpdate(5, 0, -10) == 0);
    config->unlimitedVitaminEVs = FALSE;
    assert(CalculateEVUpdate(95, 0, 10) == 100);
    assert(CalculateEVUpdate(100, 0, 10) == EV_UNCHANGED);
    assert(CalculateEVUpdate(200, 0, 10) == EV_UNCHANGED);
    assert(CalculateEVUpdate(200, 0, -10) == 190);

    config->bpPricePercent = 100;
    config->rareCandyBPPrice = 1;
    assert(GameplayConfig_GetBPPrice(ITEM_RARE_CANDY, 48) == 1);
    assert(GameplayConfig_GetBPPrice(ITEM_PROTEIN, 1) == 1);
    assert(GameplayConfig_GetBPPrice(ITEM_CHOICE_BAND, 48) == 48);
    config->bpPricePercent = 50;
    assert(GameplayConfig_GetBPPrice(ITEM_CHOICE_BAND, 48) == 24);
    assert(GameplayConfig_GetBPPrice(ITEM_PROTEIN, 1) == 1);
    assert(GameplayConfig_GetBPPrice(ITEM_RARE_CANDY, 48) == 1);
    config->rareCandyBPPrice = 7;
    assert(GameplayConfig_GetBPPrice(ITEM_RARE_CANDY, 48) == 7);
    config->bpPricePercent = 0;
    assert(GameplayConfig_GetBPPrice(ITEM_CHOICE_BAND, 48) == 0);
    assert(GameplayConfig_GetBPPrice(ITEM_RARE_CANDY, 48) == 7);
    config->rareCandyBPPrice = 0;
    assert(GameplayConfig_GetBPPrice(ITEM_RARE_CANDY, 48) == 0);
    config->bpPricePercent = 65535;
    assert(GameplayConfig_GetBPPrice(ITEM_CHOICE_BAND, 65535) == 65535);
    // Level caps follow the badge count; Expansion's scaling tables.
    assert(LevelCap_ForProgress(0, FALSE) == 14);
    assert(LevelCap_ForProgress(2, FALSE) == 26);
    assert(LevelCap_ForProgress(7, FALSE) == 50);
    assert(LevelCap_ForProgress(8, FALSE) == 62);
    assert(LevelCap_ForProgress(8, TRUE) == MAX_POKEMON_LEVEL);
    assert(LevelCap_ScaleExpWith(EXP_CAP_NONE, TRUE, 14, 50, 100) == 100);
    assert(LevelCap_ScaleExpWith(EXP_CAP_HARD, FALSE, 14, 13, 100) == 100);
    assert(LevelCap_ScaleExpWith(EXP_CAP_HARD, FALSE, 14, 14, 100) == 0);
    assert(LevelCap_ScaleExpWith(EXP_CAP_HARD, FALSE, 14, 30, 100) == 0);
    assert(LevelCap_ScaleExpWith(EXP_CAP_SOFT, FALSE, 14, 14, 100) == 25);
    assert(LevelCap_ScaleExpWith(EXP_CAP_SOFT, FALSE, 14, 15, 100) == 12);
    assert(LevelCap_ScaleExpWith(EXP_CAP_SOFT, FALSE, 14, 18, 640) == 10);
    assert(LevelCap_ScaleExpWith(EXP_CAP_SOFT, FALSE, 14, 40, 640) == 10);
    assert(LevelCap_ScaleExpWith(EXP_CAP_SOFT, TRUE, 14, 13, 160) == 180);
    assert(LevelCap_ScaleExpWith(EXP_CAP_HARD, TRUE, 14, 10, 100) == 200);
    assert(LevelCap_ScaleExpWith(EXP_CAP_HARD, TRUE, 14, 2, 100) == 200);
    assert(LevelCap_ScaleExpWith(EXP_CAP_HARD, TRUE, 14, 14, 100) == 0);

    puts("Gameplay config parsing, options, BP price, and vitamin EV checks passed.");
    return 0;
}
