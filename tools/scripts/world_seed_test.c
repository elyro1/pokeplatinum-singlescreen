// Checks the randomizer seeds and share codes for test_world_seed.py.
#include <assert.h>
#include <ctype.h>
#include <string.h>

#include "port/gameplay/world_seed.h"

#include "world_seed_golden.h"

// What generator version 1 gives, taken from the code that still used the trainer ID as the seed. A change here
// changes the worlds of existing saves and shared codes: raise WORLD_GENERATOR_VERSION and keep the old generator.
static const struct {
    u32 seed;
    BOOL randomizedStarters;
    u64 hash;
} sGolden[] = {
    { 0x00000000u, FALSE, 0x558541D42C1CDF4Full },
    { 0x00000000u, TRUE, 0x2E7DEEB711A43662ull },
    { 0x00000001u, FALSE, 0xA52E5A6C6F1176B1ull },
    { 0x00000001u, TRUE, 0x32386ED05581FA09ull },
    { 0x00003039u, FALSE, 0xBD3931BBECC3A3B9ull },
    { 0x00003039u, TRUE, 0x4A2780ABD507AA1Full },
    { 0x0119DFF7u, FALSE, 0x27006C0EF2E300C3ull },
    { 0x0119DFF7u, TRUE, 0x6A35FA8E2AE63CC1ull },
    { 0x80000000u, FALSE, 0x69E87FE96E7E9692ull },
    { 0x80000000u, TRUE, 0x38D9FC20C6160341ull },
    { 0xDEADBEEFu, FALSE, 0xEDB465051A7AE862ull },
    { 0xDEADBEEFu, TRUE, 0xCC7FA6A2D94FD4EAull },
    { 0xFFFFFFFFu, FALSE, 0x57FD87D1AAF04D08ull },
    { 0xFFFFFFFFu, TRUE, 0x9F4B85EF1A45FDFCull },
};

static u32 sTrainerID;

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
    return sTrainerID;
}

u64 OS_GetTick(void)
{
    return 1;
}

static u32 Next(u32 *state)
{
    *state ^= *state << 13;
    *state ^= *state >> 17;
    *state ^= *state << 5;
    return *state;
}

static void TestGolden(void)
{
    for (u32 i = 0; i < sizeof(sGolden) / sizeof(sGolden[0]); i++) {
        u64 hash = WorldHash(sGolden[i].seed, sGolden[i].randomizedStarters);
        if (hash != sGolden[i].hash) {
            fprintf(stderr, "seed %08X, starters %d: 0x%016llX\n", sGolden[i].seed, sGolden[i].randomizedStarters, (unsigned long long)hash);
        }
        assert(hash == sGolden[i].hash);
    }
}

static void TestCodes(void)
{
    u32 random = 0x12345678;
    long typos = 0, missed = 0;
    for (int i = 0; i < 20000; i++) {
        u32 flags = Next(&random);
        WorldCode code = {
            .seed = Next(&random),
            .version = WORLD_GENERATOR_VERSION,
            .expCap = (flags >> 8) % EXP_CAP_COUNT,
            .randomizedWildEncounters = flags & 1,
            .randomizedStarters = (flags >> 1) & 1,
            .shuffledGymLeaders = (flags >> 2) & 1,
            .randomizedTrainers = (flags >> 3) & 1,
            .missingWildSpecies = (flags >> 4) & 1,
            .nuzlocke = (flags >> 5) & 1,
            .dupes = (flags >> 6) & 1,
        };
        char text[WORLD_CODE_LENGTH + 1], lower[WORLD_CODE_LENGTH + 1];
        WorldCode parsed;
        WorldCode_Format(&code, text);
        assert(strlen(text) == WORLD_CODE_LENGTH && text[4] == '-' && text[9] == '-');
        assert(WorldCode_Parse(text, &parsed) == WORLD_CODE_OK && memcmp(&parsed, &code, sizeof(code)) == 0);

        // As people type it
        int n = 0;
        for (const char *c = text; *c != '\0'; c++) {
            if (*c != '-') {
                lower[n++] = *c == '0' ? 'o' : *c == '1' ? 'l'
                                                         : (char)tolower((unsigned char)*c);
            }
        }
        lower[n] = '\0';
        assert(WorldCode_Parse(lower, &parsed) == WORLD_CODE_OK && memcmp(&parsed, &code, sizeof(code)) == 0);

        int position = Next(&random) % WORLD_CODE_LENGTH;
        if (text[position] != '-') {
            text[position] = WorldCode_StepDigit(text[position], 1 + Next(&random) % 31);
            typos++;
            memset(&parsed, 0x55, sizeof(parsed));
            WorldCode before = parsed;
            if (WorldCode_Parse(text, &parsed) == WORLD_CODE_OK) {
                missed++;
            } else {
                assert(memcmp(&parsed, &before, sizeof(parsed)) == 0);
            }
        }
    }
    assert(missed * 1000 < typos);

    WorldCode code = { .seed = 1, .version = WORLD_GENERATOR_VERSION + 1 }, parsed;
    char text[64];
    WorldCode_Format(&code, text);
    assert(WorldCode_Parse(text, &parsed) == WORLD_CODE_NEWER);
    code.version = 0;
    WorldCode_Format(&code, text);
    assert(WorldCode_Parse(text, &parsed) == WORLD_CODE_INVALID);
    assert(WorldCode_Parse("", &parsed) == WORLD_CODE_INVALID);
    assert(WorldCode_Parse("0000-0000-000", &parsed) == WORLD_CODE_INVALID);
    assert(WorldCode_Parse("0000-0000-0000-0", &parsed) == WORLD_CODE_INVALID);
    assert(WorldCode_Parse("UUUU-UUUU-UUUU", &parsed) == WORLD_CODE_INVALID);

    // A published code must keep its meaning.
    code = (WorldCode) { .seed = 18472951, .version = 1, .expCap = EXP_CAP_HARD, .randomizedWildEncounters = TRUE, .randomizedStarters = TRUE, .shuffledGymLeaders = TRUE, .randomizedTrainers = TRUE, .missingWildSpecies = TRUE, .nuzlocke = TRUE, .dupes = TRUE };
    WorldCode_Format(&code, text);
    printf("%s ", text);

    assert(WorldCode_StepDigit('Z', 1) == '0' && WorldCode_StepDigit('0', -1) == 'Z' && WorldCode_StepDigit('H', 1) == 'J');
}

static void TestDaily(void)
{
    WorldCode today, same, tomorrow;
    WorldCode_ForDate(2026, 12, 22, &today);
    WorldCode_ForDate(2026, 12, 22, &same);
    WorldCode_ForDate(2026, 12, 23, &tomorrow);
    assert(memcmp(&today, &same, sizeof(today)) == 0 && today.seed != tomorrow.seed);
    char text[WORLD_CODE_LENGTH + 1];
    WorldCode_Format(&today, text);
    printf("%s\n", text);
    WorldCode_Today(&today);
    assert(today.version == WORLD_GENERATOR_VERSION && WorldCode_AnyRandomizer(&today) && !today.nuzlocke);
    assert(WorldSeed_Random() != WorldSeed_Random());
}

static void TestRunSeed(void)
{
    GameplayConfig gameplay;
    GameplayConfig_LoadPreset(&gameplay, GAMEPLAY_PRESET_CLASSIC);
    static RunConfig run;
    RunConfig_Init(&run, &gameplay);

    // An older run file has no seed: the trainer ID stands in, then is stored.
    sTrainerID = 0xCAFE1234;
    assert(WorldSeed_Current(NULL) == 0xCAFE1234);
    RunConfig_Begin(&run, "save1.bin");
    assert(WorldSeed_Current(NULL) == 0xCAFE1234 && RunConfig_Get()->generatorVersion == 0);
    WorldSeed_AdoptTrainerID(NULL);
    assert(RunConfig_Get()->generatorVersion == 1 && RunConfig_Get()->worldSeed == 0xCAFE1234);

    // From then on, and for new games, the trainer ID doesn't matter.
    sTrainerID = 7;
    WorldSeed_AdoptTrainerID(NULL);
    assert(WorldSeed_Current(NULL) == 0xCAFE1234);
    RunConfig_EndSession();
}

int main(void)
{
    GameplayConfig_Init();
    TestGolden();
    TestCodes();
    TestDaily();
    TestRunSeed();
    return 0;
}
