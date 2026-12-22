#ifndef POKEPLATINUM_PORT_GAMEPLAY_CONFIG_H
#define POKEPLATINUM_PORT_GAMEPLAY_CONFIG_H

#include <nitro/types.h>
#include <simulator/config/config_check.h>

#ifdef __cplusplus
extern "C" {
#endif

enum ExpCapMode {
    EXP_CAP_NONE, // Original exp gain
    EXP_CAP_HARD, // No exp at or above the level cap
    EXP_CAP_SOFT, // Reduced exp at or above the level cap
    EXP_CAP_COUNT,
};

// Battle exp multipliers, in the Tab menu's order; names and factors in gameplay_config.c.
enum ExpMultiplier {
    EXP_MULTIPLIER_0_1,
    EXP_MULTIPLIER_0_25,
    EXP_MULTIPLIER_0_5,
    EXP_MULTIPLIER_0_75,
    EXP_MULTIPLIER_1, // Original exp gain
    EXP_MULTIPLIER_1_5,
    EXP_MULTIPLIER_2,
    EXP_MULTIPLIER_3,
    EXP_MULTIPLIER_5,
    EXP_MULTIPLIER_10,
    EXP_MULTIPLIER_COUNT,
};

// Berry growth speeds, in the Tab menu's order; factors in gameplay_config.c.
enum BerryGrowthSpeed {
    BERRY_GROWTH_SPEED_1, // Original growth time
    BERRY_GROWTH_SPEED_2,
    BERRY_GROWTH_SPEED_4,
    BERRY_GROWTH_SPEED_8,
    BERRY_GROWTH_SPEED_24,
    BERRY_GROWTH_SPEED_COUNT,
};

enum BerryYieldMultiplier {
    BERRY_YIELD_MULTIPLIER_1, // Original yield
    BERRY_YIELD_MULTIPLIER_2,
    BERRY_YIELD_MULTIPLIER_3,
    BERRY_YIELD_MULTIPLIER_5,
    BERRY_YIELD_MULTIPLIER_10,
    BERRY_YIELD_MULTIPLIER_COUNT,
};

// Feebas spots in the Mt. Coronet lake each day.
enum FeebasSpots {
    FEEBAS_SPOTS_4, // Original
    FEEBAS_SPOTS_16,
    FEEBAS_SPOTS_64,
    FEEBAS_SPOTS_ALL,
    FEEBAS_SPOTS_COUNT,
};

// What happens to berries the player's Pokemon eat in battle.
enum BattleBerries {
    BATTLE_BERRIES_DEFAULT, // Used up
    BATTLE_BERRIES_REFILL, // Back after the battle
    BATTLE_BERRIES_INFINITE, // The holder never uses its own berry up; back after the battle
    BATTLE_BERRIES_COUNT,
};

typedef struct {
    BOOL prohibitBattleItems; // Player Bag items except Poke Balls; held items and trainer items are unaffected.
    BOOL forceSetBattleStyle;
    BOOL unlimitedVitaminEVs; // Retains the normal per-stat and total EV limits.
    u16 bpPricePercent; // Global BP price scale, rounded up; 100 = original, 0 = free.
    u16 rareCandyBPPrice; // Exact price; takes precedence over bpPricePercent. 0 = free.
    BOOL forgettableHMs;
    BOOL unlearnedHMs; // Compatible non-egg party members can use an HM in the bag without learning it.
    BOOL nuzlockeHMFallback; // In a Nuzlocke, any Pokemon can use an HM that no party member could learn.
    BOOL freeMoveRelearning;
    BOOL freeMoveTutors;
    BOOL mainStoryMoveTutors;
    BOOL unlimitedGreatMarshSteps;
    BOOL zeroEggCycles; // Eggs start ready to hatch; also applies to existing eggs at the next hatch check.
    BOOL instantHoneyTrees;
    BOOL betterMunchlaxOdds; // Munchlax on every honey tree, more often on the trainer ID's four (see honey_tree.c).
    BOOL weekdayEventsAnyDay; // Drifloon, the Survival Area rival, Sunyshore's ribbons and seals (see weekday_events.c).
    BOOL guaranteedFishing;
    BOOL infiniteTMs;
    BOOL levelUpHeldItemEvolutions;
    BOOL natureAndIVNPCs;
    BOOL instantSpiritomb;
    BOOL regisWithoutEventRegigigas; // Ruins statues skip the event Regigigas party check.
    BOOL gbaSlotAllGames; // Inserts a different GBA game each day; real cartridges still take precedence.
    BOOL raisedRareEncounterRates; // Lifts the 1% grass and water slots to 4-6%, taken from the most common slot.
    BOOL missingWildSpecies; // Adds Stunky, Glameow, Clamperl, Trapinch, Misdreavus, Murkrow and evolutions to wild slots.
    BOOL feebasWaterStoneEvolution;
    BOOL disableOverworldPoisonDamage;
    BOOL bpShopStarters; // The Battle Frontier attendant sells the Gen 1-4 starters for BP.
    BOOL mythicalEvents; // Darkrai, Shaymin and Arceus without Mystery Gift (see legendaries.h, also for the next three).
    BOOL frontierBrainMythicals; // Each Frontier gold print comes with a mythical.
    BOOL extraRoamers; // Raikou, Entei, Suicune, then Latias and Latios roam after the legendary birds.
    BOOL hiddenLegendaries; // Lugia, Ho-Oh, Groudon, Kyogre, Rayquaza and Mewtwo wait in Sinnoh.
    BOOL randomizedStarters; // Each type's starter line comes from Gen 1-4, fixed per save by its seed (world_seed.h).
    BOOL shuffledGymLeaders; // Gyms host a permutation of the leaders (per seed), teams scaled by badge count.
    BOOL randomizedTrainers; // Trainers' Pokemon follow the wild species mapping (not leaders, Elite Four, Cynthia).
    BOOL randomizedWildEncounters; // Wild, static and gift species map to others of similar strength (per seed).
    BOOL levelCapExpBoost; // With a cap: more exp below it, as Expansion's B_LEVEL_CAP_EXP_UP.
    BOOL multipleRegisteredItems; // Y opens a menu when several key items are registered (see registered_items.c).
    BOOL partyMenuPC; // The party menu opens the PC boxes, except in gyms, the League and Nuzlocke runs.
    BOOL typeEffectivenessHints; // The battle menus show type matchups against species seen before the battle.
    BOOL partyExpShare; // Party members that didn't battle get half of a participant's exp.
    BOOL rareCandyRespectsCap; // With a cap: Rare Candy has no effect at or above it.
    u8 expCap; // enum ExpCapMode; the cap follows the badge count (see level_cap.c).
    u8 expMultiplier; // enum ExpMultiplier; scales battle exp before the level cap.
    u8 berryGrowthSpeed; // enum BerryGrowthSpeed; growth stages only, not the harvest window or drying.
    u8 berryYieldMultiplier; // enum BerryYieldMultiplier; applied when the yield is read, so saves keep the original.
    u8 feebasSpots; // enum FeebasSpots
    u8 battleBerries; // enum BattleBerries; player's Pokemon only, not in link or Frontier battles.
    u8 tradeEvolutionLevel; // Plain trade evolutions: 1-100; 0 disables level-up evolution.
    u16 shinyRolls; // Total rolls for new eligible Pokemon; 0 and 1 preserve original odds.
    u8 friendshipGainMultiplier; // Positive friendship gains only; 0 and 1 preserve original gains.
    u8 eggHatchSpeedMultiplier; // 1 = original speed; 0 also falls back to original speed.
    u8 catchRateMultiplier; // Final catch rate: 2-10 boosts it; 0 and 1 preserve original rates.
} GameplayConfig;

// The built-in rules: what a new game starts from and what a save without a run file plays with.
void GameplayConfig_LoadDefaults(GameplayConfig *config);

enum GameplayPreset {
    GAMEPLAY_PRESET_CLASSIC, // Original Platinum rules
    GAMEPLAY_PRESET_SINGLE_SCREEN_MOD, // The mod's quality-of-life rules
    GAMEPLAY_PRESET_COUNT,
};

void GameplayConfig_LoadPreset(GameplayConfig *config, enum GameplayPreset preset);

// Loads the built-in rules, with no save's rules in effect.
void GameplayConfig_Init(void);
// The rules in effect: a loaded save's run settings (run_config.h), else the built-in rules.
GameplayConfig *GameplayConfig_Get(void);
// Puts a save's rules in effect; changes to them apply at once. NULL goes back to the built-in rules.
void GameplayConfig_SetActive(GameplayConfig *config);
// Appends "[Gameplay]" and every key=value, in the ini format GameplayConfig_ParseText reads.
void GameplayConfig_WriteText(SIM_ConfigText *text, const GameplayConfig *config);
u16 GameplayConfig_GetBPPrice(u16 item, u16 originalPrice);
// Battle exp after expMultiplier, rounded down but at least 1 when exp is.
u32 GameplayConfig_ScaleExp(u32 exp);
// A berry growth stage's length after berryGrowthSpeed, at least 1 minute.
int GameplayConfig_ScaleBerryGrowthMinutes(int minutes);
// A tree's yield after berryYieldMultiplier, capped at the bag's 999.
int GameplayConfig_ScaleBerryYield(int yield);

// Shared metadata and validated values for the Tab menu's Gameplay page.
typedef struct {
    const char *name;
    const char *label;
    const char *group;
    const char *description; // NULL when the label says enough
    unsigned int maximum;
    BOOL isBoolean;
    const char *const *valueNames; // Named values 0..maximum for choice options, else NULL
    BOOL fixedAtNewGame; // The Tab menu shows it but can't change it
} GameplayConfigOption;

unsigned int GameplayConfig_OptionCount(void);
BOOL GameplayConfig_GetOption(unsigned int index, GameplayConfigOption *option);
unsigned int GameplayConfig_GetOptionValue(const GameplayConfig *config, unsigned int index);
BOOL GameplayConfig_SetOptionValue(GameplayConfig *config, unsigned int index, unsigned int value);
// Parses the [Gameplay] section: missing, unknown and invalid entries keep the built-in values.
// FALSE, leaving config alone, when the text isn't valid ini.
BOOL GameplayConfig_ParseText(const char *text, GameplayConfig *config);
// Prints a [config] warning for each [Gameplay] line GameplayConfig_ParseText ignores.
void GameplayConfig_CheckText(const char *path, const char *text);

#ifdef __cplusplus
}
#endif

#endif
