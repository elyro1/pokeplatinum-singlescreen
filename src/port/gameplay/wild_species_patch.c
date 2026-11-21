#include "port/gameplay/wild_species_patch.h"

#include "constants/species.h"

#include "res/field/encounters/pl_enc_data.naix"

enum WildSpeciesPatchSlot {
    PATCH_LAND, // grass slot; keeps the slot's level
    PATCH_DAY, // replaces grass slot 2 or 3 in the day and twilight
    PATCH_NIGHT, // replaces grass slot 2 or 3 at night
    PATCH_SURF, // keeps the slot's level range
};

typedef struct WildSpeciesPatch {
    u16 archiveID;
    u8 kind;
    u8 slot;
    u16 retailSpecies;
    u16 species;
} WildSpeciesPatch;

// Each one takes a slot whose species stays in the same table or is common elsewhere.
// Route 228's slots 8 and 9 are left alone: the GBA slot pair takes them after the National Dex.
static const WildSpeciesPatch sPatches[] = {
    { encounters_eterna_forest, PATCH_NIGHT, 0, SPECIES_KRICKETOT, SPECIES_MURKROW },
    { encounters_eterna_forest, PATCH_NIGHT, 1, SPECIES_HOOTHOOT, SPECIES_MISDREAVUS },
    { encounters_route_206, PATCH_DAY, 1, SPECIES_PONYTA, SPECIES_TRAPINCH },
    { encounters_route_206, PATCH_NIGHT, 1, SPECIES_ZUBAT, SPECIES_STUNKY },
    { encounters_route_214, PATCH_NIGHT, 1, SPECIES_ZUBAT, SPECIES_STUNKY },
    { encounters_route_218, PATCH_DAY, 1, SPECIES_CHATOT, SPECIES_GLAMEOW },
    { encounters_route_221, PATCH_DAY, 1, SPECIES_ROSELIA, SPECIES_SKUNTANK },
    { encounters_route_222, PATCH_DAY, 1, SPECIES_CHATOT, SPECIES_PURUGLY },
    { encounters_route_223, PATCH_SURF, 3, SPECIES_MANTYKE, SPECIES_CLAMPERL },
    { encounters_route_228, PATCH_LAND, 7, SPECIES_DUGTRIO, SPECIES_FLYGON },
    { encounters_route_228, PATCH_LAND, 10, SPECIES_DIGLETT, SPECIES_VIBRAVA },
};

static int *PatchedSpecies(WildEncounters *data, const WildSpeciesPatch *patch)
{
    switch (patch->kind) {
    case PATCH_LAND:
        return &data->grassEncounters.encounters[patch->slot].species;
    case PATCH_DAY:
        return &data->dayEncounters[patch->slot];
    case PATCH_NIGHT:
        return &data->nightEncounters[patch->slot];
    case PATCH_SURF:
        return &data->surfEncounters.encounters[patch->slot].species;
    }

    return NULL;
}

void WildSpeciesPatch_Apply(WildEncounters *data, u32 archiveID)
{
    for (u32 i = 0; i < sizeof(sPatches) / sizeof(sPatches[0]); i++) {
        if (sPatches[i].archiveID != archiveID) {
            continue;
        }

        int *species = PatchedSpecies(data, &sPatches[i]);

        if (species != NULL && *species == sPatches[i].retailSpecies) {
            *species = sPatches[i].species;
        }
    }
}
