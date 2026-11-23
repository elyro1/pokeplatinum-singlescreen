#include "port/gameplay/gameplay_config.h"

#include <errno.h>
#include <simulator/config/config_check.h>
#include <simulator/config/ini.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants/items.h"

static GameplayConfig sGameplayConfig;
static GameplayConfig sActiveConfig; // A save's run settings while sActiveOverride is set
static BOOL sActiveOverride;
static BOOL sUsesFileOverrides;
static SIM_ConfigCheck sCheck;

typedef struct {
    GameplayConfig *config;
    SIM_ConfigCheck *check; // NULL: no warnings, e.g. for the settings editor's text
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
    if (preset != GAMEPLAY_PRESET_SINGLE_SCREEN_MOD) {
        return;
    }

    // Less grinding and backtracking; battle rules and catch rates stay original.
    // gameplay_config.example.ini holds the same values.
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
}

const char *GameplayConfig_PresetName(enum GameplayPreset preset)
{
    return preset == GAMEPLAY_PRESET_SINGLE_SCREEN_MOD ? "Single-screen mod" : "Classic Platinum";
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
} ConfigField;

#define FIELD(name, type, maximum, description, label, group) { #name, offsetof(GameplayConfig, name), type, maximum, description, label, group, NULL }
#define ENUM_FIELD(name, names, description, label, group) { #name, offsetof(GameplayConfig, name), CONFIG_ENUM, EXP_CAP_COUNT - 1, description, label, group, names }

static const char *const sExpCapNames[EXP_CAP_COUNT] = { "none", "hard", "soft" };

// Shared by the reader and template writer so every option has the same name and range.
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
    FIELD(missingWildSpecies, CONFIG_BOOL, 1, "Stunky, Glameow, Clamperl, Trapinch, Misdreavus, Murkrow and some evolutions appear on Routes 206, 214, 218, 221-223, 228 and in Eterna Forest.", "Add missing wild Pokemon", "Encounters & events"),
    FIELD(feebasWaterStoneEvolution, CONFIG_BOOL, 1, "Replaces the Beauty requirement.", "Evolve Feebas with a Water Stone", "Evolution & eggs"),
    ENUM_FIELD(expCap, sExpCapNames, "The cap is the next gym leader's or Cynthia's top level; it lifts after the Hall of Fame. hard: no exp at the cap. soft: exp shrinks the further a Pokemon is over it.", "Level cap", "Progression & prices"),
    FIELD(levelCapExpBoost, CONFIG_BOOL, 1, "Needs a level cap. Up to double exp the further a Pokemon is below the cap.", "More exp below the level cap", "Progression & prices"),
    FIELD(rareCandyRespectsCap, CONFIG_BOOL, 1, "Needs a level cap. Rare Candy has no effect at or above the cap.", "Rare Candy respects the level cap", "Progression & prices"),
    FIELD(bpShopStarters, CONFIG_BOOL, 1, "The southwest Exchange Service Corner attendant sells Bulbasaur through Piplup at Lv. 5 for 32 BP.", "Sell starters for BP", "Progression & prices"),
    FIELD(bpShopLegendaries, CONFIG_BOOL, 1, "Mewtwo, Raikou, Entei, Suicune, Lugia, Ho-Oh, Latias, Latios, Kyogre, Groudon and Rayquaza at Lv. 50 for 100 BP.", "Sell legendaries for BP", "Progression & prices"),
    FIELD(bpShopMythicals, CONFIG_BOOL, 1, "Mew, Celebi, Jirachi, Deoxys and Manaphy at Lv. 50 for 150 BP.", "Sell mythicals for BP", "Progression & prices"),
    FIELD(disableOverworldPoisonDamage, CONFIG_BOOL, 1, NULL, "Disable walking poison damage", "Progression & prices"),
    FIELD(randomizedStarters, CONFIG_BOOL, 1, "The grass, fire and water starters each come from Gen 1-4, fixed per save. Barry's and Lucas/Dawn's starters follow.", "Randomized starters", "Encounters & events"),
    FIELD(shuffledGymLeaders, CONFIG_BOOL, 1, "Each gym hosts a different leader, fixed per save, with a team for your badge count. The gym trainers take that leader's type.", "Shuffled gym leaders", "Battle rules"),
    FIELD(randomizedTrainers, CONFIG_BOOL, 1, "Trainers' Pokemon become the same replacement species as wild ones, fit to their level, fixed per save. Gym leaders, the Elite Four, Cynthia and the Battle Frontier are unchanged. Rival starters follow the starter setting.", "Randomized trainers", "Battle rules"),
    FIELD(randomizedWildEncounters, CONFIG_BOOL, 1, "Every wild, static and gift Pokemon becomes a Gen 1-4 species of similar strength, fixed per save. Legendaries stay. An early route always has learners for the story HMs. The Pokedex shows the National Dex.", "Randomized wild Pokemon", "Encounters & events"),
    FIELD(tradeEvolutionLevel, CONFIG_U8, 100, "Trade evolutions without an item also happen on level-up from this level. 0 = off.", "Trade evolution level", "Evolution & eggs"),
    FIELD(shinyRolls, CONFIG_U16, 100, "Each roll has a 1 in 8192 chance. 1 = original odds.", "Shiny rolls", "Encounters & events"),
    FIELD(friendshipGainMultiplier, CONFIG_U8, 10, NULL, "Friendship gain multiplier", "Progression & prices"),
    FIELD(eggHatchSpeedMultiplier, CONFIG_U8, 10, "Divides the steps between hatch checks. 1 = original speed.", "Egg hatch speed multiplier", "Evolution & eggs"),
    FIELD(catchRateMultiplier, CONFIG_U8, 10, "Applied after ball and status bonuses. 1 = original rates.", "Catch rate multiplier", "Encounters & events"),
};

#undef FIELD
#undef ENUM_FIELD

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

BOOL GameplayConfig_UsesFileOverrides(void)
{
    return sUsesFileOverrides;
}

static int GameplayConfig_IniHandler(void *user, const char *section, const char *name, const char *value, int line)
{
    ParseContext *context = user;

    if (context->check != NULL && !SIM_ConfigCheck_Key(context->check, section, name, line)) {
        return 1;
    }
    if (strcmp(section, "Gameplay") != 0) {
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

// inih reads lines of up to 200 bytes; a longer comment would spill into a bad line.
static void GameplayConfig_WriteComment(FILE *file, const char *text)
{
    const size_t width = 100;
    while (*text != '\0') {
        size_t length = strlen(text);
        if (length > width) {
            length = width;
            while (length > 0 && text[length] != ' ') {
                length--;
            }
            if (length == 0) {
                length = width;
            }
        }
        fprintf(file, "; %.*s\n", (int)length, text);
        text += length;
        while (*text == ' ') {
            text++;
        }
    }
}

static BOOL GameplayConfig_GenerateFile(void)
{
    // Exclusive creation preserves a player's existing overrides.
    FILE *file = fopen(GAMEPLAY_CONFIG_FILE_PATH, "wx");
    if (file == NULL) {
        return FALSE;
    }

    GameplayConfig defaults;
    GameplayConfig_LoadDefaults(&defaults);
    fprintf(file, "; Gameplay overrides. Edit this file and restart the game to apply changes.\n"
                  "; Delete this file and restart to regenerate built-in defaults. Missing/invalid values keep their defaults.\n"
                  "; Booleans accept true/false or 1/0. Numeric values must be non-negative integers.\n\n"
                  "[Gameplay]\n");
    for (size_t i = 0; i < sizeof(sConfigFields) / sizeof(sConfigFields[0]); i++) {
        const ConfigField *field = &sConfigFields[i];
        const char *source = (const char *)&defaults + field->offset;
        fprintf(file, "\n");
        GameplayConfig_WriteComment(file, field->description != NULL ? field->description : field->label);
        switch (field->type) {
        case CONFIG_BOOL:
            fprintf(file, "%s=%s\n", field->name, *(const BOOL *)source ? "true" : "false");
            break;
        case CONFIG_U8:
            fprintf(file, "; Range: 0-%u\n%s=%u\n", field->maximum, field->name, (unsigned int)*(const u8 *)source);
            break;
        case CONFIG_U16:
            fprintf(file, "; Range: 0-%u\n%s=%u\n", field->maximum, field->name, (unsigned int)*(const u16 *)source);
            break;
        case CONFIG_ENUM:
            fprintf(file, "; Values:");
            for (unsigned int n = 0; n <= field->maximum; n++) {
                fprintf(file, "%s%s", n == 0 ? " " : ", ", field->valueNames[n]);
            }
            fprintf(file, "\n%s=%s\n", field->name, field->valueNames[*(const u8 *)source]);
            break;
        }
    }
    BOOL success = !ferror(file);
    if (fclose(file) != 0) {
        success = FALSE;
    }
    if (!success) {
        remove(GAMEPLAY_CONFIG_FILE_PATH);
    }
    return success;
}

// Every key with its value, for SIM_ConfigCheck, --print-config and run files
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

static void GameplayConfig_LoadFile(void)
{
    sUsesFileOverrides = TRUE;
    // Create the defaults template on first start; existing files are never overwritten.
    if (!SIM_ConfigCheck_PrintOnly()) {
        GameplayConfig_GenerateFile();
    }
    GameplayConfig overrides = sGameplayConfig;
    SIM_ConfigText text = { 0 };
    GameplayConfig_WriteText(&text, &overrides);
    SIM_ConfigCheck_Init(&sCheck, GAMEPLAY_CONFIG_FILE_PATH, SIM_ConfigText_Get(&text), NULL, 0);
    SIM_ConfigText_Free(&text);

    ParseContext context = { &overrides, &sCheck };
    int result = ini_parse(GAMEPLAY_CONFIG_FILE_PATH, GameplayConfig_IniHandler, &context);
    // A malformed/unreadable file falls back to defaults, never a partially parsed config.
    SIM_ConfigCheck_ParseResult(&sCheck, result, "the whole file is ignored and every gameplay setting is at its default");
    if (result == 0) {
        sGameplayConfig = overrides;
    } else {
        for (int i = 0; i < sCheck.count; i++) {
            sCheck.entries[i].line = 0;
            sCheck.entries[i].rejectedLine = 0;
        }
    }
}

void GameplayConfig_PrintEffective(FILE *out)
{
    SIM_ConfigText text = { 0 };
    GameplayConfig_WriteText(&text, &sGameplayConfig);
    fprintf(out, "; %s%s\n", GAMEPLAY_CONFIG_FILE_PATH + 2,
        sUsesFileOverrides ? "" : " (not read: this build uses only its built-in defaults)");
    SIM_ConfigCheck_Print(&sCheck, SIM_ConfigText_Get(&text), out);
    SIM_ConfigText_Free(&text);
}

void GameplayConfig_Init(void)
{
    sUsesFileOverrides = FALSE;
    GameplayConfig_LoadDefaults(&sGameplayConfig);

    // Comment out this call to use only the defaults above: no file is generated or read,
    // and even an existing gameplay_config.ini cannot override a ROM hack's settings.
    GameplayConfig_LoadFile();
}

GameplayConfig *GameplayConfig_Get(void)
{
    return sActiveOverride ? &sActiveConfig : &sGameplayConfig;
}

const GameplayConfig *GameplayConfig_GetFile(void)
{
    return &sGameplayConfig;
}

void GameplayConfig_SetActive(const GameplayConfig *config)
{
    sActiveOverride = config != NULL;
    if (config != NULL) {
        sActiveConfig = *config;
    }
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
