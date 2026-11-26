#include "port/gameplay/gameplay_config.h"

#include <errno.h>
#include <simulator/config/config_check.h>
#include <simulator/config/ini.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants/items.h"

static GameplayConfig sDefaults;
static GameplayConfig *sActive; // A save's rules; NULL for the built-in ones

typedef struct {
    GameplayConfig *config; // NULL: only check
    SIM_ConfigCheck *check; // NULL: no warnings
} ParseContext;

void GameplayConfig_LoadDefaults(GameplayConfig *config)
{
    GameplayConfig_LoadPreset(config, GAMEPLAY_PRESET_SINGLE_SCREEN_MOD);
    // Set a ROM hack's built-in gameplay defaults here, e.g. config->prohibitBattleItems = TRUE;
    // docs/gameplay_config.md describes every option.
}

void GameplayConfig_LoadPreset(GameplayConfig *config, enum GameplayPreset preset)
{
    // Original Platinum rules, independent of a ROM hack's defaults above.
    memset(config, 0, sizeof(*config));
    config->bpPricePercent = 100;
    config->rareCandyBPPrice = 48;
    config->shinyRolls = 1;
    config->friendshipGainMultiplier = 1;
    config->eggHatchSpeedMultiplier = 1;
    config->catchRateMultiplier = 1;
    config->expMultiplier = EXP_MULTIPLIER_1;
    config->berryGrowthSpeed = BERRY_GROWTH_SPEED_1;
    config->berryYieldMultiplier = BERRY_YIELD_MULTIPLIER_1;
    config->feebasSpots = FEEBAS_SPOTS_4;
    config->battleBerries = BATTLE_BERRIES_DEFAULT;
    if (preset != GAMEPLAY_PRESET_SINGLE_SCREEN_MOD) {
        return;
    }

    // Less grinding and backtracking; battle rules and catch rates stay original.
    config->unlimitedVitaminEVs = TRUE;
    config->bpPricePercent = 25;
    config->rareCandyBPPrice = 1;
    config->forgettableHMs = TRUE;
    config->instantHoneyTrees = TRUE;
    config->guaranteedFishing = TRUE;
    config->infiniteTMs = TRUE;
    config->levelUpHeldItemEvolutions = TRUE;
    config->instantSpiritomb = TRUE;
    config->regisWithoutEventRegigigas = TRUE;
    config->gbaSlotAllGames = TRUE;
    config->raisedRareEncounterRates = TRUE;
    config->missingWildSpecies = TRUE;
    config->feebasWaterStoneEvolution = TRUE;
    config->bpShopStarters = TRUE;
    config->bpShopLegendaries = TRUE;
    config->bpShopMythicals = TRUE;
    config->rareCandyRespectsCap = TRUE;
    config->tradeEvolutionLevel = 40;
    config->shinyRolls = 16;
    config->eggHatchSpeedMultiplier = 5;
    config->berryGrowthSpeed = BERRY_GROWTH_SPEED_4;
    config->berryYieldMultiplier = BERRY_YIELD_MULTIPLIER_3;
    config->feebasSpots = FEEBAS_SPOTS_64;
    config->battleBerries = BATTLE_BERRIES_REFILL;
}

typedef enum {
    CONFIG_BOOL,
    CONFIG_U8,
    CONFIG_U16,
    CONFIG_ENUM, // u8 written and read by name
} ConfigFieldType;

typedef struct {
    const char *name;
    size_t offset;
    ConfigFieldType type;
    unsigned int maximum;
    const char *description;
    const char *label;
    const char *group;
    const char *const *valueNames;
    BOOL fixedAtNewGame;
} ConfigField;

#define FIELD(name, type, maximum, description, label, group) { #name, offsetof(GameplayConfig, name), type, maximum, description, label, group, NULL, FALSE }
#define ENUM_FIELD(name, names, count, description, label, group) { #name, offsetof(GameplayConfig, name), CONFIG_ENUM, (count) - 1, description, label, group, names, FALSE }
// A randomizer: chosen on the new-game setup screen, since changing it mid-run changes the world.
#define NEW_GAME_FIELD(name, description, label, group) { #name, offsetof(GameplayConfig, name), CONFIG_BOOL, 1, description, label, group, NULL, TRUE }

static const char *const sExpCapNames[EXP_CAP_COUNT] = { "none", "hard", "soft" };
static const char *const sExpMultiplierNames[EXP_MULTIPLIER_COUNT] = { "0.1", "0.25", "0.5", "0.75", "1", "1.5", "2", "3", "5", "10" };
static const u16 sExpMultiplierPercents[EXP_MULTIPLIER_COUNT] = { 10, 25, 50, 75, 100, 150, 200, 300, 500, 1000 };
static const char *const sBerryGrowthSpeedNames[BERRY_GROWTH_SPEED_COUNT] = { "1", "2", "4", "8", "24" };
static const u8 sBerryGrowthSpeedFactors[BERRY_GROWTH_SPEED_COUNT] = { 1, 2, 4, 8, 24 };
static const char *const sBerryYieldMultiplierNames[BERRY_YIELD_MULTIPLIER_COUNT] = { "1", "2", "3", "5", "10" };
static const u8 sBerryYieldMultiplierFactors[BERRY_YIELD_MULTIPLIER_COUNT] = { 1, 2, 3, 5, 10 };
static const char *const sFeebasSpotsNames[FEEBAS_SPOTS_COUNT] = { "4", "16", "64", "all" };
static const char *const sBattleBerriesNames[BATTLE_BERRIES_COUNT] = { "default", "refill", "infinite" };

// Shared by the reader, writer and Tab menu so every option has the same name and range.
static const ConfigField sConfigFields[] = {
    FIELD(prohibitBattleItems, CONFIG_BOOL, 1, "Poke Balls still work; held items and opponents' items are unaffected.", "Block player battle items", "Battle rules"),
    FIELD(forceSetBattleStyle, CONFIG_BOOL, 1, NULL, "Always use Set battle style", "Battle rules"),
    FIELD(unlimitedVitaminEVs, CONFIG_BOOL, 1, NULL, "Vitamins past 100 EVs", "Progression & prices"),
    FIELD(bpPricePercent, CONFIG_U16, 200, "100 = original prices, 0 = free. Rounded up.", "BP price percentage", "Progression & prices"),
    FIELD(rareCandyBPPrice, CONFIG_U16, 100, "Overrides the BP price percentage. 0 = free.", "Rare Candy BP price", "Progression & prices"),
    FIELD(forgettableHMs, CONFIG_BOOL, 1, NULL, "Allow replacing HM moves", "Moves & tutors"),
    FIELD(unlearnedHMs, CONFIG_BOOL, 1, "Any compatible party Pokemon can use the field move; badges are still required.", "Use HMs without teaching them", "Moves & tutors"),
    FIELD(freeMoveRelearning, CONFIG_BOOL, 1, NULL, "Free move relearning", "Moves & tutors"),
    FIELD(freeMoveTutors, CONFIG_BOOL, 1, NULL, "Free shard move tutors", "Moves & tutors"),
    FIELD(mainStoryMoveTutors, CONFIG_BOOL, 1, "The Route 212 tutor teaches the moves of all three shard tutors, including the post-game ones.", "All tutor moves on Route 212", "Moves & tutors"),
    FIELD(unlimitedGreatMarshSteps, CONFIG_BOOL, 1, NULL, "Unlimited Great Marsh steps", "Encounters & events"),
    FIELD(zeroEggCycles, CONFIG_BOOL, 1, "New and existing eggs hatch at the next hatch check.", "Eggs ready at next hatch check", "Evolution & eggs"),
    FIELD(instantHoneyTrees, CONFIG_BOOL, 1, NULL, "Instant Honey Tree encounters", "Encounters & events"),
    FIELD(guaranteedFishing, CONFIG_BOOL, 1, NULL, "Guaranteed fishing", "Encounters & events"),
    FIELD(infiniteTMs, CONFIG_BOOL, 1, NULL, "Reusable TMs", "Moves & tutors"),
    FIELD(levelUpHeldItemEvolutions, CONFIG_BOOL, 1, "Trade and time-of-day item evolutions happen on level-up while holding the item; the item is used up.", "Held-item evolutions on level-up", "Evolution & eggs"),
    FIELD(instantSpiritomb, CONFIG_BOOL, 1, NULL, "Skip Spiritomb conversations", "Encounters & events"),
    FIELD(regisWithoutEventRegigigas, CONFIG_BOOL, 1, "The post-game and the floor dots are still required.", "Regis without event Regigigas", "Encounters & events"),
    FIELD(gbaSlotAllGames, CONFIG_BOOL, 1, "A different GBA game counts as inserted each day: with the National Dex, its Pokemon appear in grass. The Pal Park lobby hands out all five games' gifts.", "GBA slot: all games", "Encounters & events"),
    FIELD(raisedRareEncounterRates, CONFIG_BOOL, 1, "Grass: 13/13/10/10/10/10/5/5/6/6/6/6%. Surf and rods: the 1% slot becomes 4%.", "Raise rare encounter rates", "Encounters & events"),
    FIELD(missingWildSpecies, CONFIG_BOOL, 1, "Stunky, Glameow, Clamperl, Trapinch, Misdreavus, Murkrow and some evolutions appear on Routes 206, 214, 218, 221-223, 228 and in Eterna Forest. Applies from the next area you enter.", "Add missing wild Pokemon", "Encounters & events"),
    ENUM_FIELD(berryGrowthSpeed, sBerryGrowthSpeedNames, BERRY_GROWTH_SPEED_COUNT, "Divides the time of each growth stage. Ripe berries stay as long as before, and soil dries at the original rate. 1 = original.", "Berry growth speed", "Encounters & events"),
    ENUM_FIELD(berryYieldMultiplier, sBerryYieldMultiplierNames, BERRY_YIELD_MULTIPLIER_COUNT, "Multiplies the berries a tree drops, up to 999. Also applies to trees that are already ripe. 1 = original.", "Berry yield multiplier", "Encounters & events"),
    ENUM_FIELD(feebasSpots, sFeebasSpotsNames, FEEBAS_SPOTS_COUNT, "Fishing spots for Feebas in the Mt. Coronet lake. They change daily; the original four are always among them. With randomized wild Pokemon, the spots give Feebas's replacement.", "Feebas spots", "Encounters & events"),
    ENUM_FIELD(battleBerries, sBattleBerriesNames, BATTLE_BERRIES_COUNT, "Your Pokemon's held berries. refill: berries used in battle are back afterwards. infinite: a holder never uses up its own berry, so it can trigger again. Not in link or Battle Frontier battles.", "Berries in battle", "Battle rules"),
    FIELD(feebasWaterStoneEvolution, CONFIG_BOOL, 1, "Replaces the Beauty requirement.", "Evolve Feebas with a Water Stone", "Evolution & eggs"),
    ENUM_FIELD(expMultiplier, sExpMultiplierNames, EXP_MULTIPLIER_COUNT, "Battle exp, including Exp. Share, after the Lucky Egg and trainer bonuses. The level cap applies after it. 1 = original.", "Exp multiplier", "Progression & prices"),
    ENUM_FIELD(expCap, sExpCapNames, EXP_CAP_COUNT, "The cap is the next gym leader's or Cynthia's top level; it lifts after the Hall of Fame. hard: no exp at the cap. soft: exp shrinks the further a Pokemon is over it.", "Level cap", "Progression & prices"),
    FIELD(levelCapExpBoost, CONFIG_BOOL, 1, "Needs a level cap. Up to double exp the further a Pokemon is below the cap.", "More exp below the level cap", "Progression & prices"),
    FIELD(rareCandyRespectsCap, CONFIG_BOOL, 1, "Needs a level cap. Rare Candy has no effect at or above the cap.", "Rare Candy respects the level cap", "Progression & prices"),
    FIELD(bpShopStarters, CONFIG_BOOL, 1, "The southwest Exchange Service Corner attendant sells Bulbasaur through Piplup at Lv. 5 for 32 BP.", "Sell starters for BP", "Progression & prices"),
    FIELD(bpShopLegendaries, CONFIG_BOOL, 1, "Mewtwo, Raikou, Entei, Suicune, Lugia, Ho-Oh, Latias, Latios, Kyogre, Groudon and Rayquaza at Lv. 50 for 100 BP.", "Sell legendaries for BP", "Progression & prices"),
    FIELD(bpShopMythicals, CONFIG_BOOL, 1, "Mew, Celebi, Jirachi, Deoxys and Manaphy at Lv. 50 for 150 BP.", "Sell mythicals for BP", "Progression & prices"),
    FIELD(disableOverworldPoisonDamage, CONFIG_BOOL, 1, NULL, "Disable walking poison damage", "Progression & prices"),
    NEW_GAME_FIELD(randomizedStarters, "The grass, fire and water starters each come from Gen 1-4, fixed per save. Barry's and Lucas/Dawn's starters follow.", "Randomized starters", "Encounters & events"),
    NEW_GAME_FIELD(shuffledGymLeaders, "Each gym hosts a different leader, fixed per save, with a team for your badge count. The gym trainers take that leader's type.", "Shuffled gym leaders", "Battle rules"),
    NEW_GAME_FIELD(randomizedTrainers, "Trainers' Pokemon become the same replacement species as wild ones, fit to their level, fixed per save. Gym leaders, the Elite Four, Cynthia and the Battle Frontier are unchanged. Rival starters follow the starter setting.", "Randomized trainers", "Battle rules"),
    NEW_GAME_FIELD(randomizedWildEncounters, "Every wild, static and gift Pokemon becomes a Gen 1-4 species of similar strength, fixed per save. Legendaries stay. An early route always has learners for the story HMs. The Pokedex shows the National Dex.", "Randomized wild Pokemon", "Encounters & events"),
    FIELD(tradeEvolutionLevel, CONFIG_U8, 100, "Trade evolutions without an item also happen on level-up from this level. 0 = off.", "Trade evolution level", "Evolution & eggs"),
    FIELD(shinyRolls, CONFIG_U16, 100, "Each roll has a 1 in 8192 chance. 1 = original odds.", "Shiny rolls", "Encounters & events"),
    FIELD(friendshipGainMultiplier, CONFIG_U8, 10, NULL, "Friendship gain multiplier", "Progression & prices"),
    FIELD(eggHatchSpeedMultiplier, CONFIG_U8, 10, "Divides the steps between hatch checks. 1 = original speed.", "Egg hatch speed multiplier", "Evolution & eggs"),
    FIELD(catchRateMultiplier, CONFIG_U8, 10, "Applied after ball and status bonuses. 1 = original rates.", "Catch rate multiplier", "Encounters & events"),
};

#undef FIELD
#undef ENUM_FIELD
#undef NEW_GAME_FIELD

unsigned int GameplayConfig_OptionCount(void)
{
    return sizeof(sConfigFields) / sizeof(sConfigFields[0]);
}

BOOL GameplayConfig_GetOption(unsigned int index, GameplayConfigOption *option)
{
    if (index >= GameplayConfig_OptionCount() || option == NULL) return FALSE;
    const ConfigField *field = &sConfigFields[index];
    option->name = field->name;
    option->label = field->label;
    option->group = field->group;
    option->description = field->description;
    option->maximum = field->maximum;
    option->isBoolean = field->type == CONFIG_BOOL;
    option->valueNames = field->valueNames;
    option->fixedAtNewGame = field->fixedAtNewGame;
    return TRUE;
}

unsigned int GameplayConfig_GetOptionValue(const GameplayConfig *config, unsigned int index)
{
    if (config == NULL || index >= GameplayConfig_OptionCount()) return 0;
    const ConfigField *field = &sConfigFields[index];
    const char *source = (const char *)config + field->offset;
    switch (field->type) {
    case CONFIG_BOOL: return *(const BOOL *)source ? 1 : 0;
    case CONFIG_U8:
    case CONFIG_ENUM: return *(const u8 *)source;
    case CONFIG_U16: return *(const u16 *)source;
    }
    return 0;
}

BOOL GameplayConfig_SetOptionValue(GameplayConfig *config, unsigned int index, unsigned int value)
{
    if (config == NULL || index >= GameplayConfig_OptionCount()) return FALSE;
    const ConfigField *field = &sConfigFields[index];
    if (value > field->maximum) return FALSE;
    char *destination = (char *)config + field->offset;
    switch (field->type) {
    case CONFIG_BOOL: *(BOOL *)destination = value ? TRUE : FALSE; break;
    case CONFIG_U8:
    case CONFIG_ENUM: *(u8 *)destination = (u8)value; break;
    case CONFIG_U16: *(u16 *)destination = (u16)value; break;
    }
    return TRUE;
}

static int GameplayConfig_IniHandler(void *user, const char *section, const char *name, const char *value, int line)
{
    ParseContext *context = user;

    if (strcmp(section, "Gameplay") != 0) {
        return 1;
    }
    if (context->check != NULL && !SIM_ConfigCheck_Key(context->check, section, name, line)) {
        return 1;
    }

    for (size_t i = 0; i < sizeof(sConfigFields) / sizeof(sConfigFields[0]); i++) {
        const ConfigField *field = &sConfigFields[i];
        if (strcmp(name, field->name) != 0) {
            continue;
        }

        unsigned long number;
        if (field->type == CONFIG_BOOL) {
            if (strcmp(value, "true") == 0 || strcmp(value, "TRUE") == 0 || strcmp(value, "1") == 0) {
                number = 1;
            } else if (strcmp(value, "false") == 0 || strcmp(value, "FALSE") == 0 || strcmp(value, "0") == 0) {
                number = 0;
            } else {
                // Ignore invalid values, retaining the default.
                if (context->check != NULL) {
                    SIM_ConfigCheck_BadValue(context->check, section, name, value, line, "true or false");
                }
                return 1;
            }
        } else if (field->type == CONFIG_ENUM) {
            for (number = 0; number <= field->maximum; number++) {
                if (strcmp(value, field->valueNames[number]) == 0) break;
            }
            if (number > field->maximum) {
                if (context->check != NULL) {
                    char expected[64] = "one of";
                    for (unsigned int n = 0; n <= field->maximum; n++) {
                        strncat(expected, n == 0 ? " " : ", ", sizeof(expected) - strlen(expected) - 1);
                        strncat(expected, field->valueNames[n], sizeof(expected) - strlen(expected) - 1);
                    }
                    SIM_ConfigCheck_BadValue(context->check, section, name, value, line, expected);
                }
                return 1;
            }
        } else {
            char *end = NULL;
            errno = 0;
            if (value[0] >= '0' && value[0] <= '9') {
                number = strtoul(value, &end, 10);
            }
            if (end == NULL || errno == ERANGE || *end != '\0' || number > field->maximum) {
                if (context->check != NULL) {
                    char expected[48];
                    snprintf(expected, sizeof(expected), "a number from 0 to %u", field->maximum);
                    SIM_ConfigCheck_BadValue(context->check, section, name, value, line, expected);
                }
                return 1;
            }
        }

        if (context->config == NULL) {
            break;
        }
        char *destination = (char *)context->config + field->offset;
        switch (field->type) {
        case CONFIG_BOOL:
            *(BOOL *)destination = number ? TRUE : FALSE;
            break;
        case CONFIG_U8:
        case CONFIG_ENUM:
            *(u8 *)destination = (u8)number;
            break;
        case CONFIG_U16:
            *(u16 *)destination = (u16)number;
            break;
        }
        break;
    }
    return 1; // Unknown keys are ignored for compatibility with newer configurations.
}

BOOL GameplayConfig_ParseText(const char *text, GameplayConfig *config)
{
    if (text == NULL || config == NULL) return FALSE;
    GameplayConfig parsed;
    GameplayConfig_LoadDefaults(&parsed);
    ParseContext context = { &parsed, NULL };
    if (ini_parse_string(text, GameplayConfig_IniHandler, &context) != 0) return FALSE;
    *config = parsed;
    return TRUE;
}

// Every key with its value, for run files and GameplayConfig_CheckText
void GameplayConfig_WriteText(SIM_ConfigText *text, const GameplayConfig *config)
{
    SIM_ConfigText_Printf(text, "[Gameplay]\n");
    for (unsigned int i = 0; i < GameplayConfig_OptionCount(); i++) {
        unsigned int value = GameplayConfig_GetOptionValue(config, i);
        if (sConfigFields[i].type == CONFIG_BOOL) {
            SIM_ConfigText_Printf(text, "%s=%s\n", sConfigFields[i].name, value ? "true" : "false");
        } else if (sConfigFields[i].type == CONFIG_ENUM) {
            SIM_ConfigText_Printf(text, "%s=%s\n", sConfigFields[i].name, sConfigFields[i].valueNames[value]);
        } else {
            SIM_ConfigText_Printf(text, "%s=%u\n", sConfigFields[i].name, value);
        }
    }
}

void GameplayConfig_CheckText(const char *path, const char *text)
{
    GameplayConfig defaults;
    GameplayConfig_LoadDefaults(&defaults);
    SIM_ConfigText keys = { 0 };
    GameplayConfig_WriteText(&keys, &defaults);
    SIM_ConfigCheck check = { 0 };
    SIM_ConfigCheck_Init(&check, path, SIM_ConfigText_Get(&keys), NULL, 0);
    ParseContext context = { NULL, &check };
    ini_parse_string(text, GameplayConfig_IniHandler, &context);
    SIM_ConfigCheck_Free(&check);
    SIM_ConfigText_Free(&keys);
}

void GameplayConfig_Init(void)
{
    GameplayConfig_LoadDefaults(&sDefaults);
    sActive = NULL;
}

GameplayConfig *GameplayConfig_Get(void)
{
    return sActive != NULL ? sActive : &sDefaults;
}

void GameplayConfig_SetActive(GameplayConfig *config)
{
    sActive = config;
}

// Shared by price display, affordability checks, and payment through the shop lookup.
u16 GameplayConfig_GetBPPrice(u16 item, u16 originalPrice)
{
    const GameplayConfig *config = GameplayConfig_Get();

    if (item == ITEM_RARE_CANDY) {
        return config->rareCandyBPPrice;
    }

    u32 price = ((u32)originalPrice * config->bpPricePercent + 99) / 100;
    return price > 65535 ? 65535 : price;
}

u32 GameplayConfig_ScaleExp(u32 exp)
{
    u8 multiplier = GameplayConfig_Get()->expMultiplier;
    if (exp == 0 || multiplier >= EXP_MULTIPLIER_COUNT || multiplier == EXP_MULTIPLIER_1) {
        return exp;
    }

    u64 scaled = (u64)exp * sExpMultiplierPercents[multiplier] / 100;
    return scaled == 0 ? 1 : (scaled > 0xFFFFFFFF ? 0xFFFFFFFF : (u32)scaled);
}

int GameplayConfig_ScaleBerryGrowthMinutes(int minutes)
{
    u8 speed = GameplayConfig_Get()->berryGrowthSpeed;
    if (speed >= BERRY_GROWTH_SPEED_COUNT || minutes <= 0) {
        return minutes;
    }

    int scaled = minutes / sBerryGrowthSpeedFactors[speed];
    return scaled == 0 ? 1 : scaled;
}

int GameplayConfig_ScaleBerryYield(int yield)
{
    u8 multiplier = GameplayConfig_Get()->berryYieldMultiplier;
    if (multiplier >= BERRY_YIELD_MULTIPLIER_COUNT || yield <= 0) {
        return yield;
    }

    int scaled = yield * sBerryYieldMultiplierFactors[multiplier];
    return scaled > 999 ? 999 : scaled;
}
