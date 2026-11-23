#ifndef POKEPLATINUM_PORT_GAMEPLAY_CONFIG_H
#define POKEPLATINUM_PORT_GAMEPLAY_CONFIG_H

#include <nitro/types.h>
#include <simulator/config/config_check.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

enum ExpCapMode {
    EXP_CAP_NONE, // Original exp gain
    EXP_CAP_HARD, // No exp at or above the level cap
    EXP_CAP_SOFT, // Reduced exp at or above the level cap
    EXP_CAP_COUNT,
};

typedef struct {
    BOOL prohibitBattleItems; // Player Bag items except Poke Balls; held items and trainer items are unaffected.
    BOOL forceSetBattleStyle;
    BOOL unlimitedVitaminEVs; // Retains the normal per-stat and total EV limits.
    u16 bpPricePercent; // Global BP price scale, rounded up; 100 = original, 0 = free.
    u16 rareCandyBPPrice; // Exact price; takes precedence over bpPricePercent. 0 = free.
    BOOL forgettableHMs;
    BOOL unlearnedHMs; // Compatible non-egg party members can use HMs without learning them.
    BOOL freeMoveRelearning;
    BOOL freeMoveTutors;
    BOOL mainStoryMoveTutors;
    BOOL unlimitedGreatMarshSteps;
    BOOL zeroEggCycles; // Eggs start ready to hatch; also applies to existing eggs at the next hatch check.
    BOOL instantHoneyTrees;
    BOOL guaranteedFishing;
    BOOL infiniteTMs;
    BOOL levelUpHeldItemEvolutions;
    BOOL instantSpiritomb;
    BOOL regisWithoutEventRegigigas; // Ruins statues skip the event Regigigas party check.
    BOOL gbaSlotAllGames; // Inserts a different GBA game each day; real cartridges still take precedence.
    BOOL raisedRareEncounterRates; // Lifts the 1% grass and water slots to 4-6%, taken from the most common slot.
    BOOL missingWildSpecies; // Adds Stunky, Glameow, Clamperl, Trapinch, Misdreavus, Murkrow and evolutions to wild slots.
    BOOL feebasWaterStoneEvolution;
    BOOL disableOverworldPoisonDamage;
    BOOL bpShopStarters; // The Battle Frontier attendant sells the Gen 1-4 starters for BP.
    BOOL bpShopLegendaries; // ... and the legendaries Platinum has no encounter for.
    BOOL bpShopMythicals; // ... and Mew, Celebi, Jirachi, Deoxys and Manaphy.
    BOOL randomizedStarters; // Each type's starter line comes from Gen 1-4, fixed per save by the trainer ID.
    BOOL shuffledGymLeaders; // Gyms host a permutation of the leaders (per trainer ID), teams scaled by badge count.
    BOOL randomizedTrainers; // Trainers' Pokemon follow the wild species mapping (not leaders, Elite Four, Cynthia).
    BOOL randomizedWildEncounters; // Wild, static and gift species map to others of similar strength (per trainer ID).
    BOOL levelCapExpBoost; // With a cap: more exp below it, as Expansion's B_LEVEL_CAP_EXP_UP.
    BOOL rareCandyRespectsCap; // With a cap: Rare Candy has no effect at or above it.
    u8 expCap; // enum ExpCapMode; the cap follows the badge count (see level_cap.c).
    u8 tradeEvolutionLevel; // Plain trade evolutions: 1-100; 0 disables level-up evolution.
    u16 shinyRolls; // Total rolls for new eligible Pokemon; 0 and 1 preserve original odds.
    u8 friendshipGainMultiplier; // Positive friendship gains only; 0 and 1 preserve original gains.
    u8 eggHatchSpeedMultiplier; // 1 = original speed; 0 also falls back to original speed.
    u8 catchRateMultiplier; // Final catch rate: 2-10 boosts it; 0 and 1 preserve original rates.
} GameplayConfig;

// Relative to the game working directory, like sim_config_prj.ini and the save files.
#define GAMEPLAY_CONFIG_FILE_PATH "./gameplay_config.ini"

void GameplayConfig_LoadDefaults(GameplayConfig *config);

enum GameplayPreset {
    GAMEPLAY_PRESET_CLASSIC, // Original Platinum rules
    GAMEPLAY_PRESET_SINGLE_SCREEN_MOD, // The mod's quality-of-life rules
    GAMEPLAY_PRESET_COUNT,
};

void GameplayConfig_LoadPreset(GameplayConfig *config, enum GameplayPreset preset);
const char *GameplayConfig_PresetName(enum GameplayPreset preset);

// Load defaults, create a missing config file, and apply file overrides.
// See GameplayConfig_Init's implementation to disable all file overrides for a ROM hack.
void GameplayConfig_Init(void);
// The rules in effect: a loaded save's run settings (run_config.h), else the ini.
GameplayConfig *GameplayConfig_Get(void);
// The values read from gameplay_config.ini at startup, whatever the active save uses.
const GameplayConfig *GameplayConfig_GetFile(void);
// Replaces the active rules for this session; NULL goes back to the ini values.
void GameplayConfig_SetActive(const GameplayConfig *config);
// Appends "[Gameplay]" and every key=value, in the ini format GameplayConfig_ParseText reads.
void GameplayConfig_WriteText(SIM_ConfigText *text, const GameplayConfig *config);
// Lists every gameplay setting with where its value came from (--print-config)
void GameplayConfig_PrintEffective(FILE *out);
u16 GameplayConfig_GetBPPrice(u16 item, u16 originalPrice);

// Shared metadata and validated values for the settings editor.
typedef struct {
    const char *name;
    const char *label;
    const char *group;
    const char *description; // NULL when the label says enough
    unsigned int maximum;
    BOOL isBoolean;
    const char *const *valueNames; // Named values 0..maximum for choice options, else NULL
} GameplayConfigOption;

unsigned int GameplayConfig_OptionCount(void);
BOOL GameplayConfig_GetOption(unsigned int index, GameplayConfigOption *option);
unsigned int GameplayConfig_GetOptionValue(const GameplayConfig *config, unsigned int index);
BOOL GameplayConfig_SetOptionValue(GameplayConfig *config, unsigned int index, unsigned int value);
BOOL GameplayConfig_ParseText(const char *text, GameplayConfig *config);
BOOL GameplayConfig_UsesFileOverrides(void);

#ifdef __cplusplus
}
#endif

#endif
