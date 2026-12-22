#include "port/gameplay/spoiler_log.h"

#include <nitro.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants/charcode.h"
#include "constants/heap.h"
#include "constants/narc.h"
#include "constants/species.h"
#include "generated/map_headers.h"
#include "generated/text_banks.h"

#include "overlay006/wild_encounters.h"
#include "port/gameplay/gym_leader_shuffle.h"
#include "port/gameplay/run_config.h"
#include "port/gameplay/starter_randomizer.h"
#include "port/gameplay/wild_randomizer.h"
#include "port/gameplay/world_seed.h"

#include "map_header.h"
#include "map_header_data.h"
#include "message.h"
#include "message_util.h"
#include "string_gf.h"

#define SPECIES_BYTES (NATIONAL_DEX_COUNT / 8 + 1)
#define NAME_CAPACITY 64

enum SpoilerMethod {
    METHOD_GRASS,
    METHOD_DAY,
    METHOD_NIGHT,
    METHOD_SWARM,
    METHOD_RADAR,
    METHOD_SURF,
    METHOD_OLD_ROD,
    METHOD_GOOD_ROD,
    METHOD_SUPER_ROD,
    METHOD_COUNT,
};

static const char *const sMethodNames[METHOD_COUNT] = {
    "Grass/cave", "Day", "Night", "Swarm", "Poke Radar", "Surf", "Old Rod", "Good Rod", "Super Rod"
};

typedef u8 SpeciesSet[SPECIES_BYTES];

// The game's text as UTF-8.
static void TakeString(String *string, char *out, size_t capacity)
{
    size_t n = 0;
    const charcode_t *data = String_GetData(string);
    for (; *data != CHAR_EOS && n + 4 < capacity; data++) {
        charcode_t c = *data;
        const char *text = NULL;
        if (c >= CHAR_A && c <= CHAR_Z) {
            out[n++] = 'A' + (c - CHAR_A);
        } else if (c >= CHAR_a && c <= CHAR_z) {
            out[n++] = 'a' + (c - CHAR_a);
        } else if (c >= CHAR_0 && c <= CHAR_9) {
            out[n++] = '0' + (c - CHAR_0);
        } else if (c == CHAR_e_ACUTE) {
            text = "\u00E9";
        } else if (c == CHAR_MALE) {
            text = "\u2642";
        } else if (c == CHAR_FEMALE) {
            text = "\u2640";
        } else if (c == CHAR_PERIOD) {
            text = ".";
        } else if (c == CHAR_SINGLE_QUOTE_CLOSE) {
            text = "'";
        } else if (c == CHAR_MINUS) {
            text = "-";
        } else {
            text = " ";
        }
        if (text != NULL) {
            n += snprintf(out + n, capacity - n, "%s", text);
        }
    }
    out[n] = '\0';
    String_Free(string);
}

static const char *SpeciesName(u16 species)
{
    static char sName[NAME_CAPACITY];
    TakeString(MessageUtil_SpeciesName(species, HEAP_ID_SYSTEM), sName, sizeof(sName));
    return sName;
}

static void AddSpecies(SpeciesSet set, int species)
{
    if (species > SPECIES_NONE && species <= NATIONAL_DEX_COUNT) {
        set[species / 8] |= 1 << (species % 8);
    }
}

static void AddSpeciesList(SpeciesSet set, const int *species, int count)
{
    for (int i = 0; i < count; i++) {
        AddSpecies(set, species[i]);
    }
}

static void AddMap(SpeciesSet *methods, enum MapHeaderID map)
{
    static WildEncounters sTable;
    MapHeaderData_LoadWildEncounters(&sTable, map);
    if (sTable.grassEncounters.encounterRate != 0) {
        for (int i = 0; i < MAX_GRASS_ENCOUNTERS; i++) {
            AddSpecies(methods[METHOD_GRASS], sTable.grassEncounters.encounters[i].species);
        }
        AddSpeciesList(methods[METHOD_DAY], sTable.dayEncounters, MAX_TIMED_ENCOUNTERS);
        AddSpeciesList(methods[METHOD_NIGHT], sTable.nightEncounters, MAX_TIMED_ENCOUNTERS);
        AddSpeciesList(methods[METHOD_SWARM], sTable.swarmEncounters, MAX_SWARM_ENCOUNTERS);
        AddSpeciesList(methods[METHOD_RADAR], sTable.radarEncounters, MAX_RADAR_ENCOUNTERS);
    }
    const WaterEncounters *water[] = { &sTable.surfEncounters, &sTable.oldRodEncounters, &sTable.goodRodEncounters, &sTable.superRodEncounters };
    for (int table = 0; table < (int)NELEMS(water); table++) {
        if (water[table]->encounterRate == 0) {
            continue;
        }
        for (int i = 0; i < MAX_WATER_ENCOUNTERS; i++) {
            AddSpecies(methods[METHOD_SURF + table], water[table]->encounters[i].species);
        }
    }
}

// One entry per location name, so all floors of a cave are together.
static void WriteLocations(FILE *file)
{
    MessageLoader *names = MessageLoader_Init(MSG_LOADER_LOAD_ON_DEMAND, NARC_INDEX_MSGDATA__PL_MSG, TEXT_BANK_LOCATION_NAMES, HEAP_ID_SYSTEM);
    BOOL done[RUN_AREA_COUNT] = { FALSE };
    fprintf(file, "\nWILD POKEMON BY LOCATION\n(without GBA slot, Honey Tree, Great Marsh and Trophy Garden specials: see the species list)\n");
    for (int first = 0; first < MAP_HEADER_COUNT; first++) {
        u32 label = MapHeader_GetMapLabelTextID(first);
        if (!MapHeader_HasWildEncounters(first) || label >= RUN_AREA_COUNT || done[label]) {
            continue;
        }
        done[label] = TRUE;

        SpeciesSet methods[METHOD_COUNT] = { 0 };
        for (int map = first; map < MAP_HEADER_COUNT; map++) {
            if (MapHeader_HasWildEncounters(map) && MapHeader_GetMapLabelTextID(map) == label) {
                AddMap(methods, map);
            }
        }

        char name[NAME_CAPACITY];
        TakeString(MessageLoader_GetNewString(names, label), name, sizeof(name));
        fprintf(file, "\n%s\n", name);
        for (int method = 0; method < METHOD_COUNT; method++) {
            int count = 0;
            for (int species = 1; species <= NATIONAL_DEX_COUNT; species++) {
                if (methods[method][species / 8] & (1 << (species % 8))) {
                    if (count++ == 0) {
                        fprintf(file, "  %s: ", sMethodNames[method]);
                    } else {
                        fprintf(file, ", ");
                    }
                    fprintf(file, "%s", SpeciesName(species));
                }
            }
            if (count != 0) {
                fprintf(file, "\n");
            }
        }
    }
    MessageLoader_Free(names);
}

static void WriteLog(FILE *file, SaveData *saveData)
{
    static const char *const sGyms[GYM_LEADER_COUNT] = {
        "Oreburgh", "Eterna", "Hearthome", "Veilstone", "Pastoria", "Canalave", "Snowpoint", "Sunyshore"
    };
    static const char *const sLeaders[GYM_LEADER_COUNT] = {
        "Roark", "Gardenia", "Fantina", "Maylene", "Crasher Wake", "Byron", "Candice", "Volkner"
    };
    WorldCode world;
    char code[WORLD_CODE_LENGTH + 1];
    WorldCode_FromRun(RunConfig_Get(), &world);
    WorldCode_Format(&world, code);
    fprintf(file, "Spoiler log for world %s (seed %lu, generator version %u)\n", code, (unsigned long)world.seed, (unsigned)world.version);

    if (world.randomizedStarters) {
        static const u16 sSlots[] = { SPECIES_TURTWIG, SPECIES_CHIMCHAR, SPECIES_PIPLUP };
        fprintf(file, "\nSTARTERS\n");
        for (int i = 0; i < (int)NELEMS(sSlots); i++) {
            fprintf(file, "  %s\n", SpeciesName(StarterRandomizer_MapSpecies(saveData, sSlots[i])));
        }
    }
    if (world.shuffledGymLeaders) {
        u8 leaders[GYM_LEADER_COUNT];
        GymLeaderShuffle_LeadersForSeed(world.seed, leaders);
        fprintf(file, "\nGYM LEADERS\n");
        for (int gym = 0; gym < GYM_LEADER_COUNT; gym++) {
            fprintf(file, "  %s: %s\n", sGyms[gym], sLeaders[leaders[gym]]);
        }
    }
    if (world.randomizedWildEncounters) {
        WriteLocations(file);
    }
    if (world.randomizedWildEncounters || world.randomizedTrainers) {
        fprintf(file, "\nSPECIES (original: replacement, before evolving or devolving to fit the level)\n");
        for (int species = 1; species <= NATIONAL_DEX_COUNT; species++) {
            u16 mapped = WildRandomizer_MapSpeciesAlways(species, WILD_RANDOMIZER_NO_LEVEL);
            if (mapped != species) {
                fprintf(file, "  %s: ", SpeciesName(species));
                fprintf(file, "%s\n", SpeciesName(mapped));
            }
        }
    }
}

BOOL SpoilerLog_Write(char *path, size_t capacity)
{
    SaveData *saveData = SaveData_Ptr();
    if (!RunConfig_IsActive() || RunConfig_IsReadOnly() || saveData == NULL) {
        return FALSE;
    }
    snprintf(path, capacity, "%s.spoiler.txt", CARD_PortSavePath);
    FILE *file = fopen(path, "wb");
    if (file == NULL) {
        return FALSE;
    }
    WriteLog(file, saveData);
    BOOL ok = !ferror(file);
    return fclose(file) == 0 && ok;
}
