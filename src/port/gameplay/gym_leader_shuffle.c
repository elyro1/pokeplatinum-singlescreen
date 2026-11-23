#include "port/gameplay/gym_leader_shuffle.h"

#include "constants/pokemon.h"
#include "constants/species.h"
#include "generated/items.h"
#include "generated/object_events_gfx.h"
#include "generated/trainers.h"

#include "struct_defs/trainer_data.h"

#include "port/gameplay/gameplay_config.h"

#include "heap.h"
#include "map_header_data.h"
#include "math_util.h"
#include "pokemon.h"
#include "save_player.h"
#include "trainer_info.h"

#include "gym_leader_shuffle_trainers.h"

typedef struct {
    u16 species;
    u8 level;
} GymLeaderMon;

#define TEAM_MAX 5
#define END      { SPECIES_NONE, 0 }

// [leader][stage - 1]; the last Pokemon is the ace. Stage aces match the original gym aces (14-50).
static const GymLeaderMon sTeams[GYM_LEADER_COUNT][GYM_LEADER_STAGES][TEAM_MAX] = {
    {
        // Roark
        { { SPECIES_GEODUDE, 12 }, { SPECIES_ONIX, 12 }, { SPECIES_CRANIDOS, 14 }, END },
        { { SPECIES_GEODUDE, 20 }, { SPECIES_ONIX, 20 }, { SPECIES_CRANIDOS, 22 }, END },
        { { SPECIES_ONIX, 24 }, { SPECIES_NOSEPASS, 24 }, { SPECIES_CRANIDOS, 26 }, END },
        { { SPECIES_GRAVELER, 28 }, { SPECIES_ONIX, 29 }, { SPECIES_PROBOPASS, 30 }, { SPECIES_RAMPARDOS, 32 }, END },
        { { SPECIES_GRAVELER, 33 }, { SPECIES_PUPITAR, 34 }, { SPECIES_PROBOPASS, 35 }, { SPECIES_RAMPARDOS, 37 }, END },
        { { SPECIES_GOLEM, 37 }, { SPECIES_PUPITAR, 38 }, { SPECIES_PROBOPASS, 39 }, { SPECIES_RAMPARDOS, 41 }, END },
        { { SPECIES_GOLEM, 40 }, { SPECIES_PROBOPASS, 41 }, { SPECIES_AERODACTYL, 42 }, { SPECIES_RHYPERIOR, 43 }, { SPECIES_RAMPARDOS, 44 } },
        { { SPECIES_GOLEM, 46 }, { SPECIES_PROBOPASS, 46 }, { SPECIES_AERODACTYL, 47 }, { SPECIES_RHYPERIOR, 48 }, { SPECIES_RAMPARDOS, 50 } },
    },
    {
        // Gardenia
        { { SPECIES_CHERUBI, 12 }, { SPECIES_TURTWIG, 12 }, { SPECIES_ROSELIA, 14 }, END },
        { { SPECIES_TURTWIG, 20 }, { SPECIES_CHERRIM, 20 }, { SPECIES_ROSERADE, 22 }, END },
        { { SPECIES_GROTLE, 24 }, { SPECIES_CHERRIM, 24 }, { SPECIES_ROSERADE, 26 }, END },
        { { SPECIES_SKIPLOOM, 28 }, { SPECIES_GROTLE, 29 }, { SPECIES_CHERRIM, 30 }, { SPECIES_ROSERADE, 32 }, END },
        { { SPECIES_BELLOSSOM, 33 }, { SPECIES_CHERRIM, 34 }, { SPECIES_TORTERRA, 35 }, { SPECIES_ROSERADE, 37 }, END },
        { { SPECIES_LEAFEON, 37 }, { SPECIES_BELLOSSOM, 38 }, { SPECIES_TORTERRA, 39 }, { SPECIES_ROSERADE, 41 }, END },
        { { SPECIES_JUMPLUFF, 40 }, { SPECIES_BELLOSSOM, 41 }, { SPECIES_CHERRIM, 42 }, { SPECIES_TORTERRA, 43 }, { SPECIES_ROSERADE, 44 } },
        { { SPECIES_JUMPLUFF, 46 }, { SPECIES_CHERRIM, 46 }, { SPECIES_BELLOSSOM, 47 }, { SPECIES_TORTERRA, 48 }, { SPECIES_ROSERADE, 50 } },
    },
    {
        // Fantina
        { { SPECIES_DUSKULL, 12 }, { SPECIES_GASTLY, 12 }, { SPECIES_MISDREAVUS, 14 }, END },
        { { SPECIES_SHUPPET, 20 }, { SPECIES_GASTLY, 20 }, { SPECIES_MISDREAVUS, 22 }, END },
        { { SPECIES_DUSKULL, 24 }, { SPECIES_HAUNTER, 24 }, { SPECIES_MISMAGIUS, 26 }, END },
        { { SPECIES_SHUPPET, 28 }, { SPECIES_HAUNTER, 29 }, { SPECIES_DRIFBLIM, 30 }, { SPECIES_MISMAGIUS, 32 }, END },
        { { SPECIES_SHUPPET, 33 }, { SPECIES_HAUNTER, 34 }, { SPECIES_DRIFBLIM, 35 }, { SPECIES_MISMAGIUS, 37 }, END },
        { { SPECIES_DUSCLOPS, 37 }, { SPECIES_BANETTE, 38 }, { SPECIES_GENGAR, 39 }, { SPECIES_MISMAGIUS, 41 }, END },
        { { SPECIES_BANETTE, 40 }, { SPECIES_DUSCLOPS, 41 }, { SPECIES_GENGAR, 42 }, { SPECIES_DRIFBLIM, 43 }, { SPECIES_MISMAGIUS, 44 } },
        { { SPECIES_BANETTE, 46 }, { SPECIES_DUSKNOIR, 46 }, { SPECIES_GENGAR, 47 }, { SPECIES_DRIFBLIM, 48 }, { SPECIES_MISMAGIUS, 50 } },
    },
    {
        // Maylene
        { { SPECIES_MACHOP, 12 }, { SPECIES_MEDITITE, 12 }, { SPECIES_RIOLU, 14 }, END },
        { { SPECIES_MACHOP, 20 }, { SPECIES_MEDITITE, 20 }, { SPECIES_RIOLU, 22 }, END },
        { { SPECIES_MACHOP, 24 }, { SPECIES_MEDITITE, 24 }, { SPECIES_LUCARIO, 26 }, END },
        { { SPECIES_MEDITITE, 28 }, { SPECIES_MACHOKE, 29 }, { SPECIES_BRELOOM, 30 }, { SPECIES_LUCARIO, 32 }, END },
        { { SPECIES_HITMONTOP, 33 }, { SPECIES_BRELOOM, 34 }, { SPECIES_MACHOKE, 35 }, { SPECIES_LUCARIO, 37 }, END },
        { { SPECIES_HITMONTOP, 37 }, { SPECIES_MEDICHAM, 38 }, { SPECIES_MACHAMP, 39 }, { SPECIES_LUCARIO, 41 }, END },
        { { SPECIES_HITMONTOP, 40 }, { SPECIES_BRELOOM, 41 }, { SPECIES_MEDICHAM, 42 }, { SPECIES_MACHAMP, 43 }, { SPECIES_LUCARIO, 44 } },
        { { SPECIES_HITMONTOP, 46 }, { SPECIES_BRELOOM, 46 }, { SPECIES_MEDICHAM, 47 }, { SPECIES_MACHAMP, 48 }, { SPECIES_LUCARIO, 50 } },
    },
    {
        // Crasher Wake
        { { SPECIES_BARBOACH, 12 }, { SPECIES_WOOPER, 12 }, { SPECIES_BUIZEL, 14 }, END },
        { { SPECIES_WOOPER, 20 }, { SPECIES_CARVANHA, 20 }, { SPECIES_BUIZEL, 22 }, END },
        { { SPECIES_WINGULL, 24 }, { SPECIES_QUAGSIRE, 24 }, { SPECIES_FLOATZEL, 26 }, END },
        { { SPECIES_GYARADOS, 28 }, { SPECIES_QUAGSIRE, 29 }, { SPECIES_CARVANHA, 30 }, { SPECIES_FLOATZEL, 32 }, END },
        { { SPECIES_GYARADOS, 33 }, { SPECIES_QUAGSIRE, 34 }, { SPECIES_LOMBRE, 35 }, { SPECIES_FLOATZEL, 37 }, END },
        { { SPECIES_SHARPEDO, 37 }, { SPECIES_GYARADOS, 38 }, { SPECIES_QUAGSIRE, 39 }, { SPECIES_FLOATZEL, 41 }, END },
        { { SPECIES_SHARPEDO, 40 }, { SPECIES_QUAGSIRE, 41 }, { SPECIES_GYARADOS, 42 }, { SPECIES_LUDICOLO, 43 }, { SPECIES_FLOATZEL, 44 } },
        { { SPECIES_SHARPEDO, 46 }, { SPECIES_QUAGSIRE, 46 }, { SPECIES_LUDICOLO, 47 }, { SPECIES_GYARADOS, 48 }, { SPECIES_FLOATZEL, 50 } },
    },
    {
        // Byron
        { { SPECIES_ARON, 12 }, { SPECIES_MAGNEMITE, 12 }, { SPECIES_SHIELDON, 14 }, END },
        { { SPECIES_ARON, 20 }, { SPECIES_ONIX, 20 }, { SPECIES_SHIELDON, 22 }, END },
        { { SPECIES_ARON, 24 }, { SPECIES_MAGNEMITE, 24 }, { SPECIES_SHIELDON, 26 }, END },
        { { SPECIES_MAGNEMITE, 28 }, { SPECIES_BRONZOR, 29 }, { SPECIES_STEELIX, 30 }, { SPECIES_BASTIODON, 32 }, END },
        { { SPECIES_MAGNETON, 33 }, { SPECIES_STEELIX, 34 }, { SPECIES_LAIRON, 35 }, { SPECIES_BASTIODON, 37 }, END },
        { { SPECIES_MAGNETON, 37 }, { SPECIES_STEELIX, 38 }, { SPECIES_SKARMORY, 39 }, { SPECIES_BASTIODON, 41 }, END },
        { { SPECIES_SKARMORY, 40 }, { SPECIES_MAGNETON, 41 }, { SPECIES_STEELIX, 42 }, { SPECIES_AGGRON, 43 }, { SPECIES_BASTIODON, 44 } },
        { { SPECIES_SKARMORY, 46 }, { SPECIES_MAGNEZONE, 46 }, { SPECIES_STEELIX, 47 }, { SPECIES_AGGRON, 48 }, { SPECIES_BASTIODON, 50 } },
    },
    {
        // Candice
        { { SPECIES_SWINUB, 12 }, { SPECIES_SNOVER, 12 }, { SPECIES_SNORUNT, 14 }, END },
        { { SPECIES_SPHEAL, 20 }, { SPECIES_SNOVER, 20 }, { SPECIES_SNORUNT, 22 }, END },
        { { SPECIES_SNEASEL, 24 }, { SPECIES_SWINUB, 24 }, { SPECIES_SNORUNT, 26 }, END },
        { { SPECIES_SPHEAL, 28 }, { SPECIES_SNEASEL, 29 }, { SPECIES_SNOVER, 30 }, { SPECIES_FROSLASS, 32 }, END },
        { { SPECIES_PILOSWINE, 33 }, { SPECIES_SNEASEL, 34 }, { SPECIES_SEALEO, 35 }, { SPECIES_FROSLASS, 37 }, END },
        { { SPECIES_PILOSWINE, 37 }, { SPECIES_SNEASEL, 38 }, { SPECIES_GLACEON, 39 }, { SPECIES_FROSLASS, 41 }, END },
        { { SPECIES_SNEASEL, 40 }, { SPECIES_PILOSWINE, 40 }, { SPECIES_ABOMASNOW, 42 }, { SPECIES_GLACEON, 43 }, { SPECIES_FROSLASS, 44 } },
        { { SPECIES_WEAVILE, 46 }, { SPECIES_ABOMASNOW, 46 }, { SPECIES_MAMOSWINE, 47 }, { SPECIES_GLACEON, 48 }, { SPECIES_FROSLASS, 50 } },
    },
    {
        // Volkner
        { { SPECIES_SHINX, 12 }, { SPECIES_VOLTORB, 12 }, { SPECIES_ELEKID, 14 }, END },
        { { SPECIES_PIKACHU, 20 }, { SPECIES_SHINX, 20 }, { SPECIES_ELEKID, 22 }, END },
        { { SPECIES_PIKACHU, 24 }, { SPECIES_LUXIO, 24 }, { SPECIES_ELEKID, 26 }, END },
        { { SPECIES_LUXIO, 28 }, { SPECIES_PIKACHU, 29 }, { SPECIES_JOLTEON, 30 }, { SPECIES_ELECTABUZZ, 32 }, END },
        { { SPECIES_LUXRAY, 33 }, { SPECIES_RAICHU, 34 }, { SPECIES_JOLTEON, 35 }, { SPECIES_ELECTABUZZ, 37 }, END },
        { { SPECIES_LUXRAY, 37 }, { SPECIES_RAICHU, 38 }, { SPECIES_LANTURN, 39 }, { SPECIES_ELECTIVIRE, 41 }, END },
        { { SPECIES_JOLTEON, 40 }, { SPECIES_LANTURN, 41 }, { SPECIES_RAICHU, 42 }, { SPECIES_LUXRAY, 43 }, { SPECIES_ELECTIVIRE, 44 } },
        { { SPECIES_JOLTEON, 46 }, { SPECIES_RAICHU, 46 }, { SPECIES_LANTURN, 47 }, { SPECIES_LUXRAY, 48 }, { SPECIES_ELECTIVIRE, 50 } },
    },
};

#undef END

static const u16 sLeaderTrainerIDs[GYM_LEADER_COUNT] = {
    TRAINER_LEADER_ROARK,
    TRAINER_LEADER_GARDENIA,
    TRAINER_LEADER_FANTINA,
    TRAINER_LEADER_MAYLENE,
    TRAINER_LEADER_WAKE,
    TRAINER_LEADER_BYRON,
    TRAINER_LEADER_CANDICE,
    TRAINER_LEADER_VOLKNER,
};

static const u16 sLeaderGraphics[GYM_LEADER_COUNT] = {
    OBJ_EVENT_GFX_ROARK,
    OBJ_EVENT_GFX_GARDENIA,
    OBJ_EVENT_GFX_FANTINA,
    OBJ_EVENT_GFX_MAYLENE,
    OBJ_EVENT_GFX_CRASHER_WAKE,
    OBJ_EVENT_GFX_BYRON,
    OBJ_EVENT_GFX_CANDICE,
    OBJ_EVENT_GFX_VOLKNER,
};

// The map holding each gym's leader object.
static const u16 sLeaderMaps[GYM_LEADER_COUNT] = {
    MAP_HEADER_OREBURGH_CITY_GYM,
    MAP_HEADER_ETERNA_CITY_GYM,
    MAP_HEADER_HEARTHOME_CITY_GYM_LEADER_ROOM,
    MAP_HEADER_VEILSTONE_CITY_GYM,
    MAP_HEADER_PASTORIA_CITY_GYM,
    MAP_HEADER_CANALAVE_CITY_GYM,
    MAP_HEADER_SNOWPOINT_CITY_GYM,
    MAP_HEADER_SUNYSHORE_CITY_GYM_ROOM_3,
};

// Difficulty follows the stage, so bag items and IVs come from the leader originally fought at it.
static const u16 sStageItems[GYM_LEADER_STAGES][MAX_TRAINER_ITEMS] = {
    { ITEM_POTION, ITEM_POTION },
    { ITEM_SUPER_POTION, ITEM_SUPER_POTION },
    { ITEM_SUPER_POTION, ITEM_SUPER_POTION },
    { 0 },
    { ITEM_HYPER_POTION, ITEM_HYPER_POTION },
    { ITEM_HYPER_POTION, ITEM_FULL_RESTORE },
    { ITEM_HYPER_POTION, ITEM_FULL_RESTORE },
    { ITEM_HYPER_POTION, ITEM_FULL_RESTORE },
};

static const u8 sStageIVScales[GYM_LEADER_STAGES] = { 50, 50, 100, 200, 150, 200, 250, 250 };

static u32 MixTrainerID(u32 value)
{
    // Salted so the shuffle doesn't follow the randomized starters.
    value ^= 0x6A09E667;
    value ^= value >> 16;
    value *= 0x7FEB352D;
    value ^= value >> 15;
    value *= 0x846CA68B;
    value ^= value >> 16;
    return value;
}

void GymLeaderShuffle_LeadersForID(u32 trainerID, u8 leaders[GYM_LEADER_COUNT])
{
    u32 state = MixTrainerID(trainerID);

    for (int i = 0; i < GYM_LEADER_COUNT; i++) {
        leaders[i] = i;
    }
    for (int i = GYM_LEADER_COUNT - 1; i > 0; i--) {
        state = state * 1103515245 + 12345;
        int j = (state >> 16) % (i + 1);
        u8 swap = leaders[i];
        leaders[i] = leaders[j];
        leaders[j] = swap;
    }
}

int GymLeaderShuffle_GymOfLeader(u16 trainerID)
{
    for (int i = 0; i < GYM_LEADER_COUNT; i++) {
        if (sLeaderTrainerIDs[i] == trainerID) {
            return i;
        }
    }
    return -1;
}

u16 GymLeaderShuffle_LeaderTrainerID(int leader)
{
    return leader >= 0 && leader < GYM_LEADER_COUNT ? sLeaderTrainerIDs[leader] : 0;
}

int GymLeaderShuffle_StageForBadges(int badgeCount)
{
    if (badgeCount < 0) {
        return 1;
    }
    return badgeCount >= GYM_LEADER_STAGES ? GYM_LEADER_STAGES : badgeCount + 1;
}

int GymLeaderShuffle_TeamSize(int leader, int stage)
{
    int size = 0;

    if (leader < 0 || leader >= GYM_LEADER_COUNT || stage < 1 || stage > GYM_LEADER_STAGES) {
        return 0;
    }
    while (size < TEAM_MAX && sTeams[leader][stage - 1][size].species != SPECIES_NONE) {
        size++;
    }
    return size;
}

BOOL GymLeaderShuffle_TeamMon(int leader, int stage, int slot, u16 *species, u8 *level)
{
    if (slot < 0 || slot >= GymLeaderShuffle_TeamSize(leader, stage)) {
        return FALSE;
    }
    *species = sTeams[leader][stage - 1][slot].species;
    *level = sTeams[leader][stage - 1][slot].level;
    return TRUE;
}

static BOOL IsActive(SaveData *saveData)
{
    return GameplayConfig_Get()->shuffledGymLeaders && saveData != NULL;
}

static int HostedLeader(SaveData *saveData, int gym)
{
    u8 leaders[GYM_LEADER_COUNT];
    GymLeaderShuffle_LeadersForID(TrainerInfo_ID(SaveData_GetTrainerInfo(saveData)), leaders);
    return leaders[gym];
}

u16 GymLeaderShuffle_RemapTrainer(SaveData *saveData, u16 trainerID)
{
    int gym = GymLeaderShuffle_GymOfLeader(trainerID);

    if (!IsActive(saveData) || gym < 0) {
        return trainerID;
    }
    return sLeaderTrainerIDs[HostedLeader(saveData, gym)];
}

BOOL GymLeaderShuffle_BuildParty(SaveData *saveData, u16 trainerID, Party *party, u16 items[MAX_TRAINER_ITEMS], u8 genderMod, enum HeapID heapID)
{
    int leader = GymLeaderShuffle_GymOfLeader(trainerID);

    if (!IsActive(saveData) || leader < 0) {
        return FALSE;
    }

    int stage = GymLeaderShuffle_StageForBadges(TrainerInfo_BadgeCount(SaveData_GetTrainerInfo(saveData)));
    int ivs = sStageIVScales[stage - 1] * MAX_IVS_SINGLE_STAT / MAX_IV_SCALE;
    Pokemon *mon = Pokemon_New(heapID);
    u32 oldSeed = LCRNG_GetSeed();
    u16 species;
    u8 level;

    for (int i = 0; i < MAX_TRAINER_ITEMS; i++) {
        items[i] = sStageItems[stage - 1][i];
    }

    Party_InitWithCapacity(party, MAX_PARTY_SIZE);
    for (int slot = 0; GymLeaderShuffle_TeamMon(leader, stage, slot, &species, &level); slot++) {
        // Personality as for the decomp's plain trainer parties, so natures and abilities are fixed per team.
        LCRNG_SetSeed(sStageIVScales[stage - 1] + level + species + trainerID);
        u32 rnd = LCRNG_Next();
        rnd = (rnd << 8) + genderMod;
        Pokemon_InitWith(mon, species, level, ivs, TRUE, rnd, OTID_NOT_SHINY, 0);
        Party_AddPokemon(party, mon);
    }

    LCRNG_SetSeed(oldSeed);
    Heap_Free(mon);
    return TRUE;
}

BOOL GymLeaderShuffle_IsGymTrainer(u16 trainerID)
{
    for (unsigned int i = 0; i < sizeof(sGymTrainerSpecies) / sizeof(sGymTrainerSpecies[0]); i++) {
        if (sGymTrainerSpecies[i].trainerID == trainerID) {
            return TRUE;
        }
    }
    return FALSE;
}

u16 GymLeaderShuffle_GymTrainerSpecies(SaveData *saveData, u16 trainerID, int slot, u16 species)
{
    if (!IsActive(saveData) || slot < 0 || slot >= GYM_TRAINER_MAX_SLOTS) {
        return species;
    }

    for (unsigned int i = 0; i < sizeof(sGymTrainerSpecies) / sizeof(sGymTrainerSpecies[0]); i++) {
        const GymTrainerSpecies *trainer = &sGymTrainerSpecies[i];
        if (trainer->trainerID == trainerID) {
            return slot < trainer->partySize ? trainer->species[slot][HostedLeader(saveData, trainer->gym)] : species;
        }
    }
    return species;
}

u16 GymLeaderShuffle_LeaderGraphics(SaveData *saveData, enum MapHeaderID mapHeaderID, u16 graphicsID)
{
    if (!IsActive(saveData)) {
        return graphicsID;
    }

    for (int gym = 0; gym < GYM_LEADER_COUNT; gym++) {
        if (sLeaderMaps[gym] == mapHeaderID && sLeaderGraphics[gym] == graphicsID) {
            return sLeaderGraphics[HostedLeader(saveData, gym)];
        }
    }
    return graphicsID;
}
