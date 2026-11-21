// Prints the patch table for test_wild_species_patch.py and checks the apply rules on a fake table.
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../../src/port/gameplay/wild_species_patch.c"

int main(void)
{
    for (u32 i = 0; i < sizeof(sPatches) / sizeof(sPatches[0]); i++) {
        printf("%u %u %u %u %u\n", sPatches[i].archiveID, sPatches[i].kind, sPatches[i].slot, sPatches[i].retailSpecies, sPatches[i].species);
    }

    WildEncounters data;
    memset(&data, 0, sizeof(data));
    data.nightEncounters[0] = SPECIES_KRICKETOT;
    data.nightEncounters[1] = SPECIES_NOCTOWL; // not the retail species, so it stays
    data.dayEncounters[0] = SPECIES_KRICKETOT;

    WildSpeciesPatch_Apply(&data, encounters_route_206);
    assert(data.nightEncounters[0] == SPECIES_KRICKETOT);

    WildSpeciesPatch_Apply(&data, encounters_eterna_forest);
    assert(data.nightEncounters[0] == SPECIES_MURKROW);
    assert(data.nightEncounters[1] == SPECIES_NOCTOWL);
    assert(data.dayEncounters[0] == SPECIES_KRICKETOT);

    // Applying twice (a reloaded table is already patched) changes nothing more.
    WildSpeciesPatch_Apply(&data, encounters_eterna_forest);
    assert(data.nightEncounters[0] == SPECIES_MURKROW);
    return 0;
}
