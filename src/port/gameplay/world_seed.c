#include "port/gameplay/world_seed.h"

#include <ctype.h>
#include <nitro.h>
#include <string.h>
#include <time.h>

#include "save_player.h"
#include "trainer_info.h"

// Crockford's base 32: no I, L, O or U.
static const char sDigits[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";

#define CHECKSUM_BITS 13
#define CHECKSUM_MASK ((1u << CHECKSUM_BITS) - 1)

static u32 Mix(u32 value)
{
    value ^= value >> 16;
    value *= 0x7FEB352D;
    value ^= value >> 15;
    value *= 0x846CA68B;
    value ^= value >> 16;
    return value;
}

static u32 Checksum(u64 payload)
{
    return Mix((u32)payload ^ Mix((u32)(payload >> 32) ^ 0x434F4445)) & CHECKSUM_MASK;
}

void WorldCode_FromRun(const RunConfig *run, WorldCode *code)
{
    memset(code, 0, sizeof(*code));
    code->seed = run->worldSeed;
    code->version = run->generatorVersion;
    code->expCap = run->gameplay.expCap;
    code->randomizedWildEncounters = run->gameplay.randomizedWildEncounters;
    code->randomizedStarters = run->gameplay.randomizedStarters;
    code->shuffledGymLeaders = run->gameplay.shuffledGymLeaders;
    code->randomizedTrainers = run->gameplay.randomizedTrainers;
    code->missingWildSpecies = run->gameplay.missingWildSpecies;
    code->nuzlocke = run->nuzlocke.enabled;
    code->dupes = run->nuzlocke.enabled && run->nuzlocke.dupes;
}

void WorldCode_ApplyToRun(const WorldCode *code, RunConfig *run)
{
    run->worldSeed = code->seed;
    run->generatorVersion = code->version;
    run->gameplay.expCap = code->expCap;
    run->gameplay.randomizedWildEncounters = code->randomizedWildEncounters;
    run->gameplay.randomizedStarters = code->randomizedStarters;
    run->gameplay.shuffledGymLeaders = code->shuffledGymLeaders;
    run->gameplay.randomizedTrainers = code->randomizedTrainers;
    run->gameplay.missingWildSpecies = code->missingWildSpecies;
    run->nuzlocke.enabled = code->nuzlocke;
    run->nuzlocke.dupes = code->nuzlocke && code->dupes;
}

// 60 bits, first digit first: version (5), level cap (2), seven switches, seed (32), an unused bit, checksum (13).
// The version is the first digit, so a later version can lay out the rest differently.
void WorldCode_Format(const WorldCode *code, char out[WORLD_CODE_LENGTH + 1])
{
    u64 payload = code->version;
    payload = payload << 2 | code->expCap;
    payload = payload << 1 | (code->randomizedWildEncounters != FALSE);
    payload = payload << 1 | (code->randomizedStarters != FALSE);
    payload = payload << 1 | (code->shuffledGymLeaders != FALSE);
    payload = payload << 1 | (code->randomizedTrainers != FALSE);
    payload = payload << 1 | (code->missingWildSpecies != FALSE);
    payload = payload << 1 | (code->nuzlocke != FALSE);
    payload = payload << 1 | (code->dupes != FALSE);
    payload = payload << 32 | code->seed;
    payload <<= 1;

    u64 bits = payload << CHECKSUM_BITS | Checksum(payload);
    int length = 0;
    for (int i = 0; i < WORLD_CODE_CHARS; i++) {
        if (i == 4 || i == 8) {
            out[length++] = '-';
        }
        out[length++] = sDigits[(bits >> ((WORLD_CODE_CHARS - 1 - i) * 5)) & 31];
    }
    out[length] = '\0';
}

static int DigitValue(char digit)
{
    digit = (char)toupper((unsigned char)digit);
    if (digit == 'I' || digit == 'L') {
        digit = '1';
    } else if (digit == 'O') {
        digit = '0';
    }
    const char *found = digit != '\0' ? strchr(sDigits, digit) : NULL;
    return found != NULL ? (int)(found - sDigits) : -1;
}

enum WorldCodeResult WorldCode_Parse(const char *text, WorldCode *code)
{
    u64 bits = 0;
    int count = 0;
    for (; *text != '\0'; text++) {
        if (*text == '-' || isspace((unsigned char)*text)) {
            continue;
        }
        int value = DigitValue(*text);
        if (value < 0 || count == WORLD_CODE_CHARS) {
            return WORLD_CODE_INVALID;
        }
        bits = bits << 5 | (u32)value;
        count++;
    }
    u64 payload = bits >> CHECKSUM_BITS;
    if (count != WORLD_CODE_CHARS || Checksum(payload) != (bits & CHECKSUM_MASK)) {
        return WORLD_CODE_INVALID;
    }

    WorldCode parsed = { 0 };
    parsed.version = (u8)(payload >> 42);
    if (parsed.version > WORLD_GENERATOR_VERSION) {
        return WORLD_CODE_NEWER;
    }
    parsed.expCap = (payload >> 40) & 3;
    parsed.randomizedWildEncounters = (payload >> 39) & 1;
    parsed.randomizedStarters = (payload >> 38) & 1;
    parsed.shuffledGymLeaders = (payload >> 37) & 1;
    parsed.randomizedTrainers = (payload >> 36) & 1;
    parsed.missingWildSpecies = (payload >> 35) & 1;
    parsed.nuzlocke = (payload >> 34) & 1;
    parsed.dupes = (payload >> 33) & 1;
    parsed.seed = (u32)(payload >> 1);
    if (parsed.version == 0 || parsed.expCap >= EXP_CAP_COUNT || (payload & 1) != 0) {
        return WORLD_CODE_INVALID;
    }
    *code = parsed;
    return WORLD_CODE_OK;
}

char WorldCode_StepDigit(char digit, int step)
{
    int value = DigitValue(digit);
    return sDigits[((value < 0 ? 0 : value) + step + 32) % 32];
}

BOOL WorldCode_AnyRandomizer(const WorldCode *code)
{
    return code->randomizedWildEncounters || code->randomizedStarters || code->shuffledGymLeaders || code->randomizedTrainers;
}

BOOL WorldCode_FixesOption(const char *name)
{
    // The randomizers and Nuzlocke mode can't be changed after New Game anyway.
    return strcmp(name, "expCap") == 0 || strcmp(name, "missingWildSpecies") == 0;
}

void WorldCode_ForDate(int year, int month, int day, WorldCode *code)
{
    *code = (WorldCode) {
        .seed = Mix((u32)(year * 10000 + month * 100 + day) ^ 0x4441494C),
        .version = WORLD_GENERATOR_VERSION,
        .expCap = EXP_CAP_NONE,
        .randomizedWildEncounters = TRUE,
        .randomizedStarters = TRUE,
        .shuffledGymLeaders = TRUE,
        .randomizedTrainers = TRUE,
        .missingWildSpecies = TRUE,
    };
}

void WorldCode_Today(WorldCode *code)
{
    time_t now = time(NULL);
    const struct tm *utc = gmtime(&now);
    if (utc == NULL) {
        WorldCode_ForDate(2000, 1, 1, code);
        return;
    }
    WorldCode_ForDate(utc->tm_year + 1900, utc->tm_mon + 1, utc->tm_mday, code);
}

u32 WorldSeed_Random(void)
{
    // Not from the game's generators: drawing from those would change the new game's trainer ID.
    static u32 sCalls;
    u64 tick = OS_GetTick();
    return Mix((u32)tick ^ Mix((u32)(tick >> 32) ^ Mix((u32)time(NULL) + ++sCalls * 0x9E3779B9u)));
}

u32 WorldSeed_Current(SaveData *saveData)
{
    if (RunConfig_IsActive() && RunConfig_Get()->generatorVersion != 0) {
        return RunConfig_Get()->worldSeed;
    }
    return TrainerInfo_ID(SaveData_GetTrainerInfo(saveData));
}

void WorldSeed_AdoptTrainerID(SaveData *saveData)
{
    if (!RunConfig_IsActive() || RunConfig_IsReadOnly() || RunConfig_Get()->generatorVersion != 0) {
        return;
    }
    RunConfig_Get()->worldSeed = TrainerInfo_ID(SaveData_GetTrainerInfo(saveData));
    RunConfig_Get()->generatorVersion = 1; // The generator those versions had
}
