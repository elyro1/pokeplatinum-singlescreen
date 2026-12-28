#include "port/gameplay/wild_randomizer.h"

#include <string.h>

#include "constants/species.h"

#include "port/gameplay/gameplay_config.h"
#include "port/gameplay/starter_randomizer.h"
#include "port/gameplay/world_seed.h"

#include "save_player.h"
#include "savedata.h"
#include "trainer_info.h"
#include "wild_randomizer_data.h"

#define NUM_EVOLUTIONS  (sizeof(sEvolutions) / sizeof(sEvolutions[0]))
#define NUM_EARLY_SLOTS (sizeof(sEarlySlots) / sizeof(sEarlySlots[0]))
#define ANY_BAND        0xFFFF
#define REPAIR_PASSES   12

static const u16 sSinnohStarters[WILD_RANDOMIZER_STARTER_SPECIES] = {
    SPECIES_TURTWIG, SPECIES_GROTLE, SPECIES_TORTERRA, SPECIES_CHIMCHAR, SPECIES_MONFERNO, SPECIES_INFERNAPE, SPECIES_PIPLUP, SPECIES_PRINPLUP, SPECIES_EMPOLEON
};

// Percent of the original's base stat total a replacement may differ by; widened when nothing is left.
static const u16 sBands[] = { 15, 25, 40, 70, ANY_BAND };

typedef struct {
    BOOL valid;
    u32 seed;
    u16 starters[WILD_RANDOMIZER_STARTER_SPECIES];
    u16 map[NATIONAL_DEX_COUNT + 1];
    u16 inverse[NATIONAL_DEX_COUNT + 1];
} WildRandomizerCache;

static WildRandomizerCache sCache;

static u32 Mix(u32 value)
{
    value ^= value >> 16;
    value *= 0x7FEB352D;
    value ^= value >> 15;
    value *= 0x846CA68B;
    value ^= value >> 16;
    return value;
}

static u32 NextRandom(u32 *state)
{
    *state ^= *state << 13;
    *state ^= *state >> 17;
    *state ^= *state << 5;
    return *state;
}

static BOOL IsShuffled(u16 species, const u16 *starters)
{
    if (species == SPECIES_NONE || species > NATIONAL_DEX_COUNT || sSpecies[species].excluded) {
        return FALSE;
    }
    for (int i = 0; i < WILD_RANDOMIZER_STARTER_SPECIES; i++) {
        if (starters[i] == species) {
            return FALSE;
        }
    }
    return TRUE;
}

static BOOL WithinBand(u16 original, u16 replacement, u16 band)
{
    if (band == ANY_BAND) {
        return TRUE;
    }
    int diff = (int)sSpecies[original].bst - (int)sSpecies[replacement].bst;
    if (diff < 0) {
        diff = -diff;
    }
    return diff * 100 <= band * sSpecies[original].bst;
}

// Percent the replacement's base stat total is off from the original's.
static int StrengthError(u16 original, u16 replacement)
{
    int diff = (int)sSpecies[original].bst - (int)sSpecies[replacement].bst;
    return (diff < 0 ? -diff : diff) * 100 / sSpecies[original].bst;
}

// The greedy pass leaves a few late picks far off; swapping their replacements with others' pulls them back.
static void BalanceStrength(u16 *map, const u16 *domain, u32 count)
{
    for (int pass = 0; pass < 4; pass++) {
        BOOL changed = FALSE;
        for (u32 i = 0; i < count; i++) {
            u16 a = domain[i];
            int errorA = StrengthError(a, map[a]);
            if (errorA <= sBands[0]) {
                continue;
            }
            u32 best = count;
            int bestWorst = errorA;
            for (u32 j = 0; j < count; j++) {
                u16 b = domain[j];
                if (b == a || map[b] == a || map[a] == b) {
                    continue;
                }
                int before = StrengthError(b, map[b]);
                int afterA = StrengthError(a, map[b]);
                int afterB = StrengthError(b, map[a]);
                int worst = afterA > afterB ? afterA : afterB;
                if (worst < bestWorst && worst < (before > errorA ? before : errorA)) {
                    bestWorst = worst;
                    best = j;
                }
            }
            if (best < count) {
                u16 b = domain[best];
                u16 swap = map[a];
                map[a] = map[b];
                map[b] = swap;
                changed = TRUE;
            }
        }
        if (!changed) {
            break;
        }
    }
}

static const WildRandomizerEvolution *PreEvolution(u16 species)
{
    for (u32 i = 0; i < NUM_EVOLUTIONS; i++) {
        if (sEvolutions[i].to == species) {
            return &sEvolutions[i];
        }
    }
    return NULL;
}

// The lowest level at which the species counts as plausible, along its whole line. Methods without a level
// (friendship, stones, trades) also need ten levels past the previous stage, so no Lv. 26 Gengar.
static u8 MinimumLevel(u16 species)
{
    const WildRandomizerEvolution *pre = PreEvolution(species);
    if (pre == NULL) {
        return 1;
    }
    u8 before = MinimumLevel(pre->from);
    u8 level = pre->downLevel;
    if (pre->upLevel != pre->downLevel && before + 10 > level) {
        level = before + 10;
    }
    return level > before ? level : before;
}

u16 WildRandomizer_FitToLevel(u32 seed, u16 species, u8 level)
{
    if (level == WILD_RANDOMIZER_NO_LEVEL || species == SPECIES_NONE || species > NATIONAL_DEX_COUNT) {
        return species;
    }

    const WildRandomizerEvolution *pre;
    while ((pre = PreEvolution(species)) != NULL && level < MinimumLevel(species)) {
        species = pre->from;
    }

    for (int depth = 0; depth < 3; depth++) {
        const WildRandomizerSpecies *row = &sSpecies[species];
        u32 count = 0;
        for (u32 i = row->firstEvolution; i < row->firstEvolution + row->numEvolutions; i++) {
            if (!(sEvolutions[i].flags & WR_EVO_NO_UPWARD) && level >= sEvolutions[i].upLevel) {
                count++;
            }
        }
        if (count == 0) {
            break;
        }
        // Branches (Eevee, Tyrogue, ...) pick one per save and species.
        u32 pick = Mix(seed ^ (species * 0x9E3779B9u)) % count;
        for (u32 i = row->firstEvolution; i < row->firstEvolution + row->numEvolutions; i++) {
            if (!(sEvolutions[i].flags & WR_EVO_NO_UPWARD) && level >= sEvolutions[i].upLevel && pick-- == 0) {
                species = sEvolutions[i].to;
                break;
            }
        }
    }
    return species;
}

u16 WildRandomizer_Strength(u16 species)
{
    return species <= NATIONAL_DEX_COUNT && !sSpecies[species].excluded ? sSpecies[species].bst : 0;
}

// HMs the species or a non-trade evolution of it can learn.
static u8 LineHMs(u16 species)
{
    const WildRandomizerSpecies *row = &sSpecies[species];
    u8 hms = row->hms;
    for (u32 i = row->firstEvolution; i < row->firstEvolution + row->numEvolutions; i++) {
        if (!(sEvolutions[i].flags & WR_EVO_TRADE)) {
            hms |= LineHMs(sEvolutions[i].to);
        }
    }
    return hms;
}

static u8 EarlyCoverage(const WildRandomizerCache *cache)
{
    u8 hms = 0;
    for (u32 i = 0; i < NUM_EARLY_SLOTS; i++) {
        hms |= LineHMs(WildRandomizer_FitToLevel(cache->seed, cache->map[sEarlySlots[i].species], sEarlySlots[i].level));
    }
    return hms;
}

static int CountBits(u8 value)
{
    int count = 0;
    for (; value; value &= value - 1) {
        count++;
    }
    return count;
}

static void Swap(WildRandomizerCache *cache, u16 original, u16 replacement)
{
    u16 owner = cache->inverse[replacement];
    u16 previous = cache->map[original];
    cache->map[original] = replacement;
    cache->map[owner] = previous;
    cache->inverse[replacement] = original;
    cache->inverse[previous] = owner;
}

// Gives a random early species a replacement that adds the most missing HMs; FALSE when none does.
static BOOL RepairOnce(WildRandomizerCache *cache, u8 missing, u32 *random)
{
    for (u32 band = 1; band < sizeof(sBands) / sizeof(sBands[0]); band++) {
        int bestScore = 0;
        u32 ties = 0;
        u16 bestOriginal = SPECIES_NONE, bestReplacement = SPECIES_NONE;

        for (u32 i = 0; i < NUM_EARLY_SLOTS; i++) {
            u16 original = sEarlySlots[i].species;
            BOOL firstSlot = TRUE;
            for (u32 j = 0; j < i; j++) {
                if (sEarlySlots[j].species == original) {
                    firstSlot = FALSE;
                }
            }
            if (!firstSlot || !IsShuffled(original, cache->starters)) {
                continue;
            }
            for (u16 replacement = 1; replacement <= NATIONAL_DEX_COUNT; replacement++) {
                if (replacement == cache->map[original] || !IsShuffled(replacement, cache->starters)
                    || !WithinBand(original, replacement, sBands[band])) {
                    continue;
                }
                u16 fitted = WildRandomizer_FitToLevel(cache->seed, replacement, sEarlySlots[i].level);
                int score = CountBits(LineHMs(fitted) & missing);
                if (score == 0 || score < bestScore) {
                    continue;
                }
                if (score > bestScore) {
                    bestScore = score;
                    ties = 0;
                }
                if (NextRandom(random) % ++ties == 0) {
                    bestOriginal = original;
                    bestReplacement = replacement;
                }
            }
        }

        if (bestScore > 0) {
            Swap(cache, bestOriginal, bestReplacement);
            return TRUE;
        }
    }
    return FALSE;
}

static void Build(WildRandomizerCache *cache)
{
    u16 domain[NATIONAL_DEX_COUNT];
    u16 order[NATIONAL_DEX_COUNT];
    BOOL used[NATIONAL_DEX_COUNT + 1];
    u32 count = 0;
    u32 random = Mix(cache->seed ^ 0x57494C44) | 1;

    for (u16 species = 0; species <= NATIONAL_DEX_COUNT; species++) {
        cache->map[species] = species;
        used[species] = FALSE;
        if (IsShuffled(species, cache->starters)) {
            domain[count++] = species;
        }
    }

    memcpy(order, domain, count * sizeof(order[0]));
    for (u32 i = count - 1; i > 0; i--) {
        u32 j = NextRandom(&random) % (i + 1);
        u16 swap = order[i];
        order[i] = order[j];
        order[j] = swap;
    }

    for (u32 i = 0; i < count; i++) {
        u16 original = order[i];
        u16 replacement = original;

        for (u32 band = 0; band < sizeof(sBands) / sizeof(sBands[0]); band++) {
            u32 candidates = 0;
            for (u32 j = 0; j < count; j++) {
                if (!used[domain[j]] && domain[j] != original && WithinBand(original, domain[j], sBands[band])) {
                    candidates++;
                }
            }
            if (candidates == 0) {
                continue;
            }
            u32 pick = NextRandom(&random) % candidates;
            for (u32 j = 0; j < count; j++) {
                if (!used[domain[j]] && domain[j] != original && WithinBand(original, domain[j], sBands[band]) && pick-- == 0) {
                    replacement = domain[j];
                    break;
                }
            }
            break;
        }
        // Only the original itself is left unused when the loop found nothing.
        used[replacement] = TRUE;
        cache->map[original] = replacement;
    }

    BalanceStrength(cache->map, domain, count);
    for (u16 species = 0; species <= NATIONAL_DEX_COUNT; species++) {
        cache->inverse[cache->map[species]] = species;
    }

    for (int pass = 0; pass < REPAIR_PASSES; pass++) {
        u8 missing = WILD_RANDOMIZER_REQUIRED_HMS & ~EarlyCoverage(cache);
        if (missing == 0 || !RepairOnce(cache, missing, &random)) {
            break;
        }
    }
    // Bidoof's line learns all six, as in the original game.
    if ((WILD_RANDOMIZER_REQUIRED_HMS & ~EarlyCoverage(cache)) != 0) {
        Swap(cache, SPECIES_BIDOOF, SPECIES_BIDOOF);
    }
}

static const WildRandomizerCache *CacheFor(u32 seed, const u16 *starters)
{
    if (!sCache.valid || sCache.seed != seed || memcmp(sCache.starters, starters, sizeof(sCache.starters)) != 0) {
        sCache.seed = seed;
        memcpy(sCache.starters, starters, sizeof(sCache.starters));
        Build(&sCache);
        sCache.valid = TRUE;
    }
    return &sCache;
}

u16 WildRandomizer_MapSpeciesForSeed(u32 seed, const u16 *starters, u16 species, u8 level)
{
    if (!IsShuffled(species, starters)) {
        return species;
    }
    return WildRandomizer_FitToLevel(seed, CacheFor(seed, starters)->map[species], level);
}

u16 WildRandomizer_SourceSpeciesForSeed(u32 seed, const u16 *starters, u16 species)
{
    if (!IsShuffled(species, starters)) {
        return species;
    }
    return CacheFor(seed, starters)->inverse[species];
}

u8 WildRandomizer_EarlyHMCoverage(u32 seed, const u16 *starters)
{
    return EarlyCoverage(CacheFor(seed, starters));
}

static BOOL CurrentSaveAlways(u32 *seed, u16 *starters, BOOL requireOption)
{
    SaveData *saveData = SaveData_Ptr();
    if ((requireOption && !GameplayConfig_Get()->randomizedWildEncounters) || saveData == NULL) {
        return FALSE;
    }
    *seed = WorldSeed_Current(saveData);
    for (int i = 0; i < WILD_RANDOMIZER_STARTER_SPECIES; i++) {
        starters[i] = StarterRandomizer_MapSpecies(saveData, sSinnohStarters[i]);
    }
    return TRUE;
}

static BOOL CurrentSave(u32 *seed, u16 *starters)
{
    return CurrentSaveAlways(seed, starters, TRUE);
}

u16 WildRandomizer_MapSpeciesAlways(u16 species, u8 level)
{
    u32 seed;
    u16 starters[WILD_RANDOMIZER_STARTER_SPECIES];
    return CurrentSaveAlways(&seed, starters, FALSE) ? WildRandomizer_MapSpeciesForSeed(seed, starters, species, level) : species;
}

u16 WildRandomizer_MapSpecies(u16 species, u8 level)
{
    u32 seed;
    u16 starters[WILD_RANDOMIZER_STARTER_SPECIES];
    return CurrentSave(&seed, starters) ? WildRandomizer_MapSpeciesForSeed(seed, starters, species, level) : species;
}

u16 WildRandomizer_SourceSpecies(u16 species)
{
    u32 seed;
    u16 starters[WILD_RANDOMIZER_STARTER_SPECIES];
    return CurrentSave(&seed, starters) ? WildRandomizer_SourceSpeciesForSeed(seed, starters, species) : species;
}

static void MapSlot(int *species, int level)
{
    *species = WildRandomizer_MapSpecies((u16)*species, (u8)level);
}

void WildRandomizer_ApplyToTable(WildEncounters *data)
{
    if (!GameplayConfig_Get()->randomizedWildEncounters) {
        return;
    }

    GrassEncounter *grass = data->grassEncounters.encounters;
    // Timed, swarm, radar and GBA species replace fixed grass slots, so they take those slots' levels.
    for (int i = 0; i < MAX_TIMED_ENCOUNTERS; i++) {
        MapSlot(&data->dayEncounters[i], grass[2 + i].level);
        MapSlot(&data->nightEncounters[i], grass[2 + i].level);
    }
    for (int i = 0; i < MAX_SWARM_ENCOUNTERS; i++) {
        MapSlot(&data->swarmEncounters[i], grass[i].level);
    }
    static const u8 sRadarSlots[MAX_RADAR_ENCOUNTERS] = { 4, 5, 10, 11 };
    for (int i = 0; i < MAX_RADAR_ENCOUNTERS; i++) {
        MapSlot(&data->radarEncounters[i], grass[sRadarSlots[i]].level);
    }
    int *gba[] = { data->dualSlotRubyEncounters, data->dualSlotSapphireEncounters, data->dualSlotEmeraldEncouters, data->dualSlotFireredEncounters, data->dualSlotLeafgreenEncounters };
    for (u32 game = 0; game < sizeof(gba) / sizeof(gba[0]); game++) {
        for (int i = 0; i < MAX_DUAL_SLOT_ENCOUNTERS; i++) {
            MapSlot(&gba[game][i], grass[8 + i].level);
        }
    }
    for (int i = 0; i < MAX_GRASS_ENCOUNTERS; i++) {
        MapSlot(&grass[i].species, grass[i].level);
    }

    WaterEncounters *water[] = { &data->surfEncounters, &data->oldRodEncounters, &data->goodRodEncounters, &data->superRodEncounters };
    for (u32 table = 0; table < sizeof(water) / sizeof(water[0]); table++) {
        for (int i = 0; i < MAX_WATER_ENCOUNTERS; i++) {
            WaterEncounter *slot = &water[table]->encounters[i];
            MapSlot(&slot->species, slot->minLevel);
        }
    }
}

BOOL WildRandomizer_ShowsNationalDex(const Pokedex *pokedex)
{
    return Pokedex_IsNationalDexObtained(pokedex) || GameplayConfig_Get()->randomizedWildEncounters;
}

BOOL WildRandomizer_LocalDexCountsAsComplete(BOOL gameCompleted)
{
    return GameplayConfig_Get()->randomizedWildEncounters && gameCompleted;
}
