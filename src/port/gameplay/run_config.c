#include "port/gameplay/run_config.h"

#include <ctype.h>
#include <errno.h>
#include <simulator/config/ini.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants/battle.h"
#include "constants/items.h"
#include "constants/species.h"

#include "port/assets/file_commit.h"
#include "port/gameplay/run_setup.h"
#include "port/gameplay/world_seed.h"

#include "roaming_pokemon.h"

static RunConfig sRun;
static BOOL sActive; // sRun holds the session's run settings
static const char *sReadOnlyReason; // Why the save's sidecar couldn't be read; NULL if it could
static char *sOwner; // The save the session belongs to; NULL at the main menu
static char *sAlias;

void RunConfig_Init(RunConfig *run, const GameplayConfig *gameplay)
{
    memset(run, 0, sizeof(*run));
    run->gameplay = *gameplay;
}

void RunSetup_BuildConfig(const u8 *values, const WorldCode *code, RunConfig *run)
{
    GameplayConfig gameplay;
    switch (values[ROW_RULES]) {
    case RULES_CLASSIC:
        GameplayConfig_LoadPreset(&gameplay, GAMEPLAY_PRESET_CLASSIC);
        break;
    default:
        // The Single-screen mod preset plus any defaults a ROM hack set in code.
        GameplayConfig_LoadDefaults(&gameplay);
        break;
    }
    BOOL randomize = values[ROW_RANDOMIZER] != 0;
    gameplay.randomizedWildEncounters = randomize;
    gameplay.randomizedStarters = randomize;
    gameplay.shuffledGymLeaders = randomize;
    gameplay.randomizedTrainers = randomize;
    gameplay.expCap = values[ROW_LEVEL_CAP];
    RunConfig_Init(run, &gameplay);
    run->nuzlocke.enabled = values[ROW_MODE] != 0;
    run->nuzlocke.dupes = run->nuzlocke.enabled && values[ROW_DUPES] == 0;
    // Without encounters to spare, a randomized Nuzlocke could run out of HM users, under the classic rules too.
    if (run->nuzlocke.enabled && randomize) {
        run->gameplay.nuzlockeHMFallback = TRUE;
    }

    if (values[ROW_SEED] == SEED_RANDOM) {
        run->worldSeed = code->seed;
        run->generatorVersion = code->version;
        return;
    }
    WorldCode_ApplyToRun(code, run);
    run->sharedWorld = TRUE;
    if (code->nuzlocke && WorldCode_AnyRandomizer(code)) {
        run->gameplay.nuzlockeHMFallback = TRUE;
    }
}

BOOL NuzlockeRun_RecordBattle(NuzlockeRun *run, u32 area, u32 resultMask, u16 caughtSpecies)
{
    // Any end but a catch uses the area up: a KO, either side fleeing, Roar or a whiteout.
    BOOL caught = resultMask == BATTLE_RESULT_CAPTURED_MON;
    return NuzlockeRun_CloseArea(run, area, caught, caught ? caughtSpecies : 0);
}

BOOL NuzlockeRun_RulesActive(const NuzlockeRun *run)
{
    return run->enabled && !run->failed;
}

enum RunAreaState NuzlockeRun_AreaState(const NuzlockeRun *run, u32 area, u16 *species)
{
    if (species != NULL) {
        *species = 0;
    }
    if (area >= RUN_AREA_COUNT) {
        return RUN_AREA_OPEN;
    }
    if (species != NULL && run->areaState[area] == RUN_AREA_CAUGHT) {
        *species = run->areaSpecies[area];
    }
    return run->areaState[area];
}

BOOL NuzlockeRun_CloseArea(NuzlockeRun *run, u32 area, BOOL caught, u16 species)
{
    if (area >= RUN_AREA_COUNT || run->areaState[area] != RUN_AREA_OPEN) {
        return FALSE;
    }
    run->areaState[area] = caught ? RUN_AREA_CAUGHT : RUN_AREA_FAILED;
    run->areaSpecies[area] = caught ? species : 0;
    return TRUE;
}

BOOL NuzlockeRun_FindDead(const NuzlockeRun *run, u32 personality, u32 otID, u8 *kind)
{
    for (u32 i = 0; i < run->deadCount; i++) {
        if (run->dead[i].personality == personality && run->dead[i].otID == otID) {
            if (kind != NULL) {
                *kind = run->dead[i].kind;
            }
            return TRUE;
        }
    }
    return FALSE;
}

BOOL NuzlockeRun_AddDead(NuzlockeRun *run, u32 personality, u32 otID, u8 kind)
{
    if (NuzlockeRun_FindDead(run, personality, otID, NULL)) {
        return TRUE;
    }
    if (run->deadCount >= RUN_DEAD_MAX) {
        return FALSE;
    }
    RunDeadMon *mon = &run->dead[run->deadCount++];
    mon->personality = personality;
    mon->otID = otID;
    mon->kind = kind;
    return TRUE;
}

u32 NuzlockeRun_CountDead(const NuzlockeRun *run, u8 kind)
{
    u32 count = 0;
    for (u32 i = 0; i < run->deadCount; i++) {
        count += run->dead[i].kind == kind;
    }
    return count;
}

void NuzlockeRun_AddFamily(u8 *families, u16 baseSpecies)
{
    if (baseSpecies < NUZLOCKE_FAMILY_BYTES * 8) {
        families[baseSpecies / 8] |= 1 << (baseSpecies % 8);
    }
}

BOOL NuzlockeRun_HasFamily(const u8 *families, u16 baseSpecies)
{
    return baseSpecies < NUZLOCKE_FAMILY_BYTES * 8 && (families[baseSpecies / 8] & (1 << (baseSpecies % 8))) != 0;
}

BOOL NuzlockeRun_ShouldReroll(const NuzlockeRun *run, u32 area, u16 baseSpecies, int tries, const u8 *families)
{
    // Past the limit the encounter stands, so a table of only caught lines still has encounters.
    return NuzlockeRun_RulesActive(run) && run->dupes && run->ballsObtained && tries < NUZLOCKE_REROLL_LIMIT
        && NuzlockeRun_AreaState(run, area, NULL) == RUN_AREA_OPEN && NuzlockeRun_HasFamily(families, baseSpecies);
}

int NuzlockeRun_GraveyardBox(const u8 *freeSlots, int boxCount)
{
    if (boxCount <= 0) {
        return -1;
    }
    if (freeSlots[boxCount - 1] != 0) {
        return boxCount - 1;
    }
    for (int box = 0; box < boxCount - 1; box++) {
        if (freeSlots[box] != 0) {
            return box;
        }
    }
    return -1;
}

static BOOL ParseBool(const char *value, BOOL *out)
{
    if (strcmp(value, "true") == 0 || strcmp(value, "1") == 0) {
        *out = TRUE;
    } else if (strcmp(value, "false") == 0 || strcmp(value, "0") == 0) {
        *out = FALSE;
    } else {
        return FALSE;
    }
    return TRUE;
}

static BOOL ParseNumber(const char *text, int base, unsigned long maximum, unsigned long *out, const char **end)
{
    char *stop = NULL;
    errno = 0;
    // strtoul would also take signs and spaces.
    if (base == 16 ? !isxdigit((unsigned char)text[0]) : !isdigit((unsigned char)text[0])) {
        return FALSE;
    }
    unsigned long number = strtoul(text, &stop, base);
    if (stop == text || errno == ERANGE || number > maximum) {
        return FALSE;
    }
    *out = number;
    if (end != NULL) {
        *end = stop;
    } else if (*stop != '\0') {
        return FALSE;
    }
    return TRUE;
}

static const u16 sRoamerSpecies[RUN_ROAMER_COUNT] = {
    [ROAMING_SLOT_RAIKOU - ROAMING_SLOT_MAX] = SPECIES_RAIKOU,
    [ROAMING_SLOT_ENTEI - ROAMING_SLOT_MAX] = SPECIES_ENTEI,
    [ROAMING_SLOT_SUICUNE - ROAMING_SLOT_MAX] = SPECIES_SUICUNE,
    [ROAMING_SLOT_LATIAS - ROAMING_SLOT_MAX] = SPECIES_LATIAS,
    [ROAMING_SLOT_LATIOS - ROAMING_SLOT_MAX] = SPECIES_LATIOS,
};

RunRoamer *RunConfig_FindRoamer(RunConfig *run, u16 species)
{
    for (int i = 0; i < RUN_ROAMER_COUNT; i++) {
        if (sRoamerSpecies[i] == species) {
            return &run->roamers[i];
        }
    }
    return NULL;
}

static void RunConfig_ParseRoamer(RunRoamer *roamer, u16 species, const char *value)
{
    static const struct {
        u8 base;
        unsigned long maximum;
    } sFields[] = {
        { 10, RI_MAX - 1 }, // Route index
        { 16, 0xFFFFFFFFul }, // IVs
        { 16, 0xFFFFFFFFul }, // Personality
        { 10, 100 }, // Level
        { 10, 0xFFFF }, // HP
        { 10, 0xFF }, // Status
    };
    unsigned long fields[NELEMS(sFields)];
    RunRoamer parsed = { 0 };

    if (strcmp(value, "caught") == 0) {
        parsed.state = RUN_ROAMER_CAUGHT;
    } else if (strcmp(value, "defeated") == 0) {
        parsed.state = RUN_ROAMER_DEFEATED;
    } else if (strcmp(value, "reset") == 0) {
        parsed.state = RUN_ROAMER_RESET;
    } else if (strncmp(value, "roaming", 7) == 0) {
        // The rest is only complete with every field: a roamer that lost one comes back from Oak.
        const char *text = value + 7;
        parsed.state = RUN_ROAMER_RESET;
        *roamer = parsed;
        for (size_t i = 0; i < NELEMS(sFields); i++) {
            if (*text != ':' || !ParseNumber(text + 1, sFields[i].base, sFields[i].maximum, &fields[i], &text)) {
                return;
            }
        }
        if (*text != '\0' || fields[3] == 0 || fields[4] == 0) {
            return;
        }
        parsed.state = RUN_ROAMER_ROAMING;
        parsed.routeIndex = (u8)fields[0];
        parsed.roamer.ivs = (u32)fields[1];
        parsed.roamer.personality = (u32)fields[2];
        parsed.roamer.level = (u8)fields[3];
        parsed.roamer.currentHP = (u16)fields[4];
        parsed.roamer.status = (u8)fields[5];
        parsed.roamer.species = species;
        parsed.roamer.active = TRUE;
    } else {
        return;
    }
    *roamer = parsed;
}

typedef struct {
    RunConfig *config;
    BOOL hasRunSection;
    BOOL hasSeed;
    BOOL badSeed;
    BOOL newerWorld;
} RunConfigParser;

// Unlike the other sections, a bad line here is an error: another seed would be another world.
static void RunConfig_ParseWorld(RunConfigParser *parser, const char *name, const char *value)
{
    unsigned long number;
    parser->hasRunSection = TRUE;
    if (strcmp(name, "seed") == 0) {
        parser->hasSeed = ParseNumber(value, 10, 0xFFFFFFFFul, &number, NULL);
        parser->badSeed |= !parser->hasSeed;
        parser->config->worldSeed = parser->hasSeed ? (u32)number : 0;
    } else if (strcmp(name, "generatorVersion") == 0) {
        if (!ParseNumber(value, 10, 0xFFFF, &number, NULL) || number == 0) {
            parser->badSeed = TRUE;
        } else if (number > WORLD_GENERATOR_VERSION) {
            parser->newerWorld = TRUE;
        } else {
            parser->config->generatorVersion = (u8)number;
        }
    } else if (strcmp(name, "shared") == 0) {
        ParseBool(value, &parser->config->sharedWorld);
    }
}

// Unknown keys and bad values are skipped: a damaged line loses only itself.
static int RunConfig_IniHandler(void *user, const char *section, const char *name, const char *value, int line)
{
    RunConfigParser *parser = user;
    RunConfig *config = parser->config;
    NuzlockeRun *run = &config->nuzlocke;
    (void)line;

    if (strcmp(section, "Run") == 0) {
        RunConfig_ParseWorld(parser, name, value);
    } else if (strcmp(section, "Nuzlocke") == 0) {
        if (strcmp(name, "enabled") == 0) {
            ParseBool(value, &run->enabled);
        } else if (strcmp(name, "dupes") == 0) {
            ParseBool(value, &run->dupes);
        } else if (strcmp(name, "ballsObtained") == 0) {
            ParseBool(value, &run->ballsObtained);
        } else if (strcmp(name, "state") == 0) {
            if (strcmp(value, "failed") == 0) {
                run->failed = TRUE;
            } else if (strcmp(value, "active") == 0) {
                run->failed = FALSE;
            }
        }
    } else if (strcmp(section, "Areas") == 0) {
        unsigned long area, species;
        if (!ParseNumber(name, 10, RUN_AREA_COUNT - 1, &area, NULL)) {
            return 1;
        }
        if (strcmp(value, "failed") == 0) {
            run->areaState[area] = RUN_AREA_FAILED;
            run->areaSpecies[area] = 0;
        } else if (strcmp(value, "open") == 0) {
            run->areaState[area] = RUN_AREA_OPEN;
            run->areaSpecies[area] = 0;
        } else if (strncmp(value, "caught:", 7) == 0 && ParseNumber(value + 7, 10, 0xFFFF, &species, NULL)) {
            run->areaState[area] = RUN_AREA_CAUGHT;
            run->areaSpecies[area] = (u16)species;
        }
    } else if (strcmp(section, "Dead") == 0) {
        unsigned long personality, otID;
        const char *end;
        if (!ParseNumber(name, 16, 0xFFFFFFFFul, &personality, &end) || *end != '-'
            || !ParseNumber(end + 1, 16, 0xFFFFFFFFul, &otID, NULL)) {
            return 1;
        }
        u8 kind;
        if (strcmp(value, "fainted") == 0) {
            kind = RUN_DEAD_FAINTED;
        } else if (strcmp(value, "ineligible") == 0) {
            kind = RUN_DEAD_INELIGIBLE;
        } else {
            return 1;
        }
        NuzlockeRun_AddDead(run, (u32)personality, (u32)otID, kind);
    } else if (strcmp(section, "Roamers") == 0) {
        unsigned long species;
        RunRoamer *roamer = ParseNumber(name, 10, 0xFFFF, &species, NULL) ? RunConfig_FindRoamer(config, (u16)species) : NULL;
        if (roamer != NULL) {
            RunConfig_ParseRoamer(roamer, (u16)species, value);
        }
    } else if (strcmp(section, "Scenes") == 0) {
        unsigned long discoveries;
        if (strcmp(name, "discoveries") == 0 && ParseNumber(value, 16, 0xFFFFFFFFul, &discoveries, NULL)) {
            config->discoveries = (u32)discoveries;
        } else if (strcmp(name, "snorlax") == 0) {
            config->snorlax = strcmp(value, "caught") == 0 ? RUN_SCENE_CAUGHT
                : strcmp(value, "defeated") == 0           ? RUN_SCENE_DEFEATED
                                                           : RUN_SCENE_WAITING;
        }
    } else if (strcmp(section, "RegisteredItems") == 0) {
        // The value is only the order; items are written in order.
        unsigned long item;
        if (config->registeredItemCount < REGISTERED_ITEMS_EXTRA_MAX && ParseNumber(name, 10, NUM_ITEMS, &item, NULL) && item != 0) {
            for (int i = 0; i < config->registeredItemCount; i++) {
                if (config->registeredItems[i] == item) {
                    return 1;
                }
            }
            config->registeredItems[config->registeredItemCount++] = (u16)item;
        }
    }
    return 1;
}

// NULL when it could be parsed, else why not.
static const char *RunConfig_ParseReason(const char *text, RunConfig *run)
{
    RunConfig parsed;
    RunConfigParser parser = { .config = &parsed };
    memset(&parsed, 0, sizeof(parsed));
    // Options a newer game added are missing from older run files and keep the built-in values.
    if (text == NULL || !GameplayConfig_ParseText(text, &parsed.gameplay)) {
        return "This save's run file can't be read.";
    }
    if (ini_parse_string(text, RunConfig_IniHandler, &parser) != 0) {
        return "This save's run file can't be read.";
    }
    if (parser.newerWorld) {
        return "This save's randomized world needs a newer version of the game.";
    }
    if (parser.badSeed || (parser.hasRunSection && (!parser.hasSeed || parsed.generatorVersion == 0))) {
        return "The seed in this save's run file is damaged.";
    }
    *run = parsed;
    return NULL;
}

BOOL RunConfig_Parse(const char *text, RunConfig *run)
{
    return RunConfig_ParseReason(text, run) == NULL;
}

void RunConfig_Write(SIM_ConfigText *text, const RunConfig *run)
{
    const NuzlockeRun *nuzlocke = &run->nuzlocke;
    SIM_ConfigText_Printf(text, "; Run settings of the save next to this file: gameplay rules and Nuzlocke progress.\n"
                                "; The game rewrites this file whenever it saves; keep it with the save when copying.\n\n");
    if (run->generatorVersion != 0) {
        SIM_ConfigText_Printf(text, "[Run]\nseed=%lu\ngeneratorVersion=%u\nshared=%s\n\n", (unsigned long)run->worldSeed, (unsigned)run->generatorVersion, run->sharedWorld ? "true" : "false");
    }
    GameplayConfig_WriteText(text, &run->gameplay);
    SIM_ConfigText_Printf(text, "\n[Nuzlocke]\nenabled=%s\ndupes=%s\nstate=%s\nballsObtained=%s\n", nuzlocke->enabled ? "true" : "false", nuzlocke->dupes ? "true" : "false", nuzlocke->failed ? "failed" : "active", nuzlocke->ballsObtained ? "true" : "false");
    // Areas by location name text ID; open areas are left out.
    SIM_ConfigText_Printf(text, "\n[Areas]\n");
    for (u32 area = 0; area < RUN_AREA_COUNT; area++) {
        if (nuzlocke->areaState[area] == RUN_AREA_CAUGHT) {
            SIM_ConfigText_Printf(text, "%u=caught:%u\n", (unsigned)area, (unsigned)nuzlocke->areaSpecies[area]);
        } else if (nuzlocke->areaState[area] == RUN_AREA_FAILED) {
            SIM_ConfigText_Printf(text, "%u=failed\n", (unsigned)area);
        }
    }
    // Personality-OT ID, both hex.
    SIM_ConfigText_Printf(text, "\n[Dead]\n");
    for (u32 i = 0; i < nuzlocke->deadCount; i++) {
        const RunDeadMon *mon = &nuzlocke->dead[i];
        SIM_ConfigText_Printf(text, "%08lx-%08lx=%s\n", (unsigned long)mon->personality, (unsigned long)mon->otID, mon->kind == RUN_DEAD_INELIGIBLE ? "ineligible" : "fainted");
    }
    // Item IDs on Y, besides the one the save itself registers.
    SIM_ConfigText_Printf(text, "\n[RegisteredItems]\n");
    for (int i = 0; i < run->registeredItemCount; i++) {
        SIM_ConfigText_Printf(text, "%u=%d\n", (unsigned)run->registeredItems[i], i + 2);
    }
    // Species: roaming:route:IVs:personality:level:HP:status, or how it ended. Left out until its wave starts.
    SIM_ConfigText_Printf(text, "\n[Roamers]\n");
    for (int i = 0; i < RUN_ROAMER_COUNT; i++) {
        const RunRoamer *extra = &run->roamers[i];
        const Roamer *roamer = &extra->roamer;
        if (extra->state == RUN_ROAMER_ROAMING) {
            SIM_ConfigText_Printf(text, "%u=roaming:%u:%08lx:%08lx:%u:%u:%u\n", (unsigned)sRoamerSpecies[i], (unsigned)extra->routeIndex, (unsigned long)roamer->ivs, (unsigned long)roamer->personality, (unsigned)roamer->level, (unsigned)roamer->currentHP, (unsigned)roamer->status);
        } else if (extra->state != RUN_ROAMER_WAITING) {
            SIM_ConfigText_Printf(text, "%u=%s\n", (unsigned)sRoamerSpecies[i], extra->state == RUN_ROAMER_CAUGHT ? "caught" : extra->state == RUN_ROAMER_DEFEATED ? "defeated"
                                                                                                                                                                   : "reset");
        }
    }
    SIM_ConfigText_Printf(text, "\n[Scenes]\n");
    if (run->discoveries) {
        SIM_ConfigText_Printf(text, "discoveries=%04X\n", (unsigned)run->discoveries);
    }
    // Leave Snorlax out while it is still there.
    if (run->snorlax != RUN_SCENE_WAITING) {
        SIM_ConfigText_Printf(text, "snorlax=%s\n", run->snorlax == RUN_SCENE_CAUGHT ? "caught" : "defeated");
    }
}

void RunConfig_SidecarPath(const char *savePath, char *out, size_t capacity)
{
    snprintf(out, capacity, "%s" RUN_CONFIG_SUFFIX, savePath);
}

static char *RunConfig_SidecarAlloc(const char *savePath)
{
    size_t size = strlen(savePath) + sizeof(RUN_CONFIG_SUFFIX);
    char *path = malloc(size);
    if (path != NULL) {
        RunConfig_SidecarPath(savePath, path, size);
    }
    return path;
}

static char *RunConfig_ReadText(const char *path)
{
    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        return NULL;
    }
    char *text = NULL;
    size_t length = 0, capacity = 0;
    char buffer[4096];
    size_t count;
    BOOL ok = TRUE;
    while (ok && (count = fread(buffer, 1, sizeof(buffer), file)) != 0) {
        if (length + count + 1 > capacity) {
            capacity = (length + count + 1) * 2;
            char *grown = realloc(text, capacity);
            if (grown == NULL) {
                ok = FALSE;
                break;
            }
            text = grown;
        }
        memcpy(text + length, buffer, count);
        length += count;
    }
    if (ferror(file)) {
        ok = FALSE;
    }
    fclose(file);
    if (!ok || text == NULL || memchr(text, '\0', length) != NULL) {
        free(text);
        return NULL;
    }
    text[length] = '\0';
    return text;
}

BOOL RunConfig_ReadForSave(const char *savePath, RunConfig *run)
{
    char *path = RunConfig_SidecarAlloc(savePath);
    char *text = path != NULL ? RunConfig_ReadText(path) : NULL;
    BOOL ok = text != NULL && RunConfig_Parse(text, run);
    free(text);
    free(path);
    return ok;
}

static void RunConfig_SetOwner(const char *savePath)
{
    free(sOwner);
    sOwner = NULL;
    if (savePath != NULL) {
        sOwner = malloc(strlen(savePath) + 1);
        if (sOwner != NULL) {
            strcpy(sOwner, savePath);
        }
    }
}

// Older versions kept one game-wide gameplay_config.ini. A save from then has no run file, so it
// takes those rules once; its next save writes them to its run file and the ini isn't read again.
static void RunConfig_ImportLegacyRules(GameplayConfig *gameplay)
{
    char *text = RunConfig_ReadText(RUN_CONFIG_LEGACY_GAMEPLAY_PATH);
    if (text == NULL) {
        return;
    }
    if (GameplayConfig_ParseText(text, gameplay)) {
        GameplayConfig_CheckText(RUN_CONFIG_LEGACY_GAMEPLAY_PATH, text);
        fprintf(stderr, "[run] save has no run file; using the rules from %s\n", RUN_CONFIG_LEGACY_GAMEPLAY_PATH);
    } else {
        fprintf(stderr, "[run] save has no run file and %s can't be read; using the default rules\n", RUN_CONFIG_LEGACY_GAMEPLAY_PATH);
    }
    free(text);
}

BOOL RunConfig_LoadForSave(const char *savePath)
{
    RunConfig_SetOwner(savePath);
    char *path = RunConfig_SidecarAlloc(savePath);
    char *text = path != NULL ? RunConfig_ReadText(path) : NULL;
    const char *reason = text != NULL ? RunConfig_ParseReason(text, &sRun) : "This save's run file can't be read.";
    BOOL read = reason == NULL;
    sReadOnlyReason = NULL;
    if (read) {
        GameplayConfig_CheckText(path, text);
    } else {
        GameplayConfig defaults;
        GameplayConfig_LoadDefaults(&defaults);
        FILE *probe = path != NULL ? fopen(path, "rb") : NULL;
        if (probe != NULL) {
            // Keep the session from overwriting a file it couldn't read.
            fclose(probe);
            fprintf(stderr, "[run] %s: %s This session plays the default rules and won't touch the file.\n", path, reason);
            sReadOnlyReason = reason;
        } else {
            RunConfig_ImportLegacyRules(&defaults);
        }
        RunConfig_Init(&sRun, &defaults);
    }
    free(text);
    free(path);
    sActive = TRUE;
    GameplayConfig_SetActive(&sRun.gameplay);
    return read;
}

void RunConfig_Begin(const RunConfig *run, const char *savePath)
{
    RunConfig_SetOwner(savePath);
    sRun = *run;
    sActive = TRUE;
    sReadOnlyReason = NULL;
    GameplayConfig_SetActive(&sRun.gameplay);
}

void RunConfig_EndSession(void)
{
    RunConfig_SetOwner(NULL);
    sActive = FALSE;
    sReadOnlyReason = NULL;
    GameplayConfig_SetActive(NULL);
}

BOOL RunConfig_IsActive(void)
{
    return sActive;
}

BOOL RunConfig_IsReadOnly(void)
{
    return sReadOnlyReason != NULL;
}

const char *RunConfig_ReadOnlyReason(void)
{
    return sReadOnlyReason;
}

RunConfig *RunConfig_Get(void)
{
    return &sRun;
}

void RunConfig_SetSaveAlias(const char *savePath)
{
    free(sAlias);
    sAlias = NULL;
    if (savePath != NULL) {
        sAlias = malloc(strlen(savePath) + 1);
        if (sAlias != NULL) {
            strcpy(sAlias, savePath);
        }
    }
}

static BOOL RunConfig_WriteFile(const char *path, const RunConfig *run)
{
    size_t size = strlen(path) + 8;
    char *temporary = malloc(size);
    if (temporary == NULL) {
        return FALSE;
    }
    snprintf(temporary, size, "%s.tmp", path);
    SIM_ConfigText text = { 0 };
    RunConfig_Write(&text, run);
    const char *data = SIM_ConfigText_Get(&text);
    size_t length = strlen(data);
    FILE *file = fopen(temporary, "wb");
    BOOL ok = file != NULL;
    if (file != NULL) {
        ok = fwrite(data, 1, length, file) == length;
        if (!PC_FileSync(file)) {
            ok = FALSE;
        }
        if (fclose(file) != 0) {
            ok = FALSE;
        }
    }
    if (ok) {
        ok = PC_FileReplace(temporary, path);
    }
    if (!ok) {
        remove(temporary);
        fprintf(stderr, "[run] Could not write %s\n", path);
    }
    SIM_ConfigText_Free(&text);
    free(temporary);
    return ok;
}

void RunConfig_OnSaveWritten(const char *savePath)
{
    if (!sActive || sReadOnlyReason != NULL || savePath == NULL
        || ((sOwner == NULL || strcmp(savePath, sOwner) != 0) && (sAlias == NULL || strcmp(savePath, sAlias) != 0))) {
        return;
    }
    char *path = RunConfig_SidecarAlloc(savePath);
    if (path != NULL) {
        RunConfig_WriteFile(path, &sRun);
    }
    free(path);
}

BOOL RunConfig_MoveSidecar(const char *fromSavePath, const char *toSavePath)
{
    char *from = RunConfig_SidecarAlloc(fromSavePath);
    char *to = RunConfig_SidecarAlloc(toSavePath);
    BOOL ok = FALSE;
    if (from != NULL && to != NULL) {
        FILE *probe = fopen(from, "rb");
        if (probe == NULL) {
            ok = TRUE; // Nothing to move
        } else {
            fclose(probe);
            ok = PC_FileReplace(from, to);
        }
    }
    free(to);
    free(from);
    return ok;
}

void RunConfig_RemoveSidecar(const char *savePath)
{
    char *path = RunConfig_SidecarAlloc(savePath);
    if (path != NULL) {
        remove(path);
    }
    free(path);
}
